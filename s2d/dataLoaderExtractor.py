import inspect
import ast
import textwrap
import torch
from torch.utils.data import DataLoader, TensorDataset

# =====================================================================
# 1. AST NAME EXTRACTOR
# =====================================================================
class ASTNameExtractor(ast.NodeVisitor):
    """Helper to extract all base variable names from a complex AST node."""
    def __init__(self):
        self.names = set()
        
    def visit_Name(self, node):
        self.names.add(node.id)
        self.generic_visit(node)

def extract_names(node):
    if node is None: return set()
    extractor = ASTNameExtractor()
    extractor.visit(node)
    return extractor.names

# =====================================================================
# 2. THE BFS DATAFLOW TRACER
# =====================================================================
class DataFlowTracer(ast.NodeVisitor):
    """Builds a dependency graph of variables and finds the compiled model arguments."""
    def __init__(self):
        self.smart_compile_vars = set()      # Variables holding the compiled model
        self.smart_compile_vars_args = set()     # Variables passed as arguments to the compiled model
        self.dependencies = {}         # target_var -> set_of_source_vars

    def add_deps(self, target, sources):
        if target not in self.dependencies:
            self.dependencies[target] = set()
        self.dependencies[target].update(sources)

    def visit_Assign(self, node):
        # check if this is: compiled = smart_compile(...)
        is_smart_compile = False
        if isinstance(node.value, ast.Call):
            if isinstance(node.value.func, ast.Name) and node.value.func.id == 'smart_compile':
                is_smart_compile = True
        
        # Extract all variables on the right hand side
        source_names = extract_names(node.value)
        
        # Link the left-hand side targets to the right-hand side sources
        for target in node.targets:
            target_names = extract_names(target)
            if is_smart_compile:
                self.smart_compile_vars.update(target_names)
            else:
                for t in target_names:
                    self.add_deps(t, source_names)
                    
        self.generic_visit(node)
        
    def visit_For(self, node):
        # 2. Track loops: for x, y in ds: -> 'x' depends on 'ds', 'y' depends on 'ds'
        target_names = extract_names(node.target)
        source_names = extract_names(node.iter)
        for t in target_names:
            self.add_deps(t, source_names)
            
        self.generic_visit(node)
        
    def visit_Call(self, node):
        # 3. Catch where compiled(...) is invoked
        func_names = extract_names(node.func)
        
        # If the function being called is our compiled model
        if any(name in self.smart_compile_vars for name in func_names):
            for arg in node.args:
                self.smart_compile_vars_args.update(extract_names(arg))
            for kw in node.keywords:
                self.smart_compile_vars_args.update(extract_names(kw.value))
                
        self.generic_visit(node)

# =====================================================================
# 3. THE BFS BACKWARD TRACE LOGIC
# =====================================================================
def find_dataloader_via_dataflow(frame) -> DataLoader:
    """
    Traces the dataflow backward from the compiled model's arguments using BFS.
    """
    try:
        source = textwrap.dedent(inspect.getsource(frame))
        tree = ast.parse(source)
    except Exception:
        return None
    
    # Parse the AST and build the dependency graph
    tracer = DataFlowTracer()
    tracer.visit(tree)
    
    # 
    queue = list(tracer.smart_compile_vars_args)
    visited = set()
    
    while queue:
        var_name = queue.pop(0) # Pop front of queue
        
        if var_name in visited:
            continue
        visited.add(var_name)
        
        # Check this variable in the caller's memory
        if var_name in frame.f_locals:
            obj = frame.f_locals[var_name]
        else:
            obj = frame.f_globals.get(var_name)
        
        if isinstance(obj, DataLoader):
            return obj # Target Found!
            
        # If not found, add dependencies to the back of the queue
        if var_name in tracer.dependencies:
            queue.extend(tracer.dependencies[var_name])
            
    return None
