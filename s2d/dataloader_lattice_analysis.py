import ast
import inspect
import textwrap
from typing import Dict, Set, Tuple, Optional, Callable, Any
from enum import Enum
from dataclasses import dataclass
import torch
from torch.utils.data import DataLoader, BatchSampler, SequentialSampler, RandomSampler


# ============================================================================
# LATTICE THEORY: ABSTRACT DOMAIN FOR DIMENSION VARIABILITY
# ============================================================================

class Variability(Enum):
    """
    Lattice L = {⊥, Static, Static_major, Dynamic, ⊤}
    
    Intuition:
        ⊥     = impossible/unreachable state
        Static = provably constant across all iterations
        Dynamic = provably variable across iterations
        ⊤     = unknown / too conservative to decide
    
    Lattice operations:
        Join (⊔): least upper bound = union of possibilities
    """
    BOTTOM = 0      # Impossible
    STATIC = 1      # Constant
    STATIC_MAJOR = 1.5 # last_batch is not same as batch_size
    DYNAMIC = 2     # Variable
    TOP = 3         # Unknown


def lattice_join(left: Variability, right: Variability) -> Variability:
    
    if left == right:
        return left
    
    # Any union with TOP is TOP
    if Variability.TOP in (left, right):
        return Variability.TOP
    
    # Any union with DYNAMIC is DYNAMIC
    if Variability.DYNAMIC in (left, right):
        return Variability.DYNAMIC
    
    # Any union with STATIC_MAJOR is STATIC_MAJOR
    if Variability.STATIC_MAJOR in (left, right):
        return Variability.STATIC_MAJOR
    
    # Any union with STATIC is STATIC
    if Variability.STATIC in (left, right):
        return Variability.STATIC
    
    # Both BOTTOM
    return Variability.BOTTOM


@dataclass(frozen=True)
class DimensionVariability:
    
    dim_index: int
    variability: Variability
    reason: str = "" 
    
    def join(self, other: "DimensionVariability") -> "DimensionVariability":
        """Confluence: merge with another dimension analysis."""
        assert self.dim_index == other.dim_index
        new_var = lattice_join(self.variability, other.variability)
        new_reason = f"({self.reason} ⊔ {other.reason})"
        return DimensionVariability(self.dim_index, new_var, new_reason)
    
    def __repr__(self):
        return f"Dim[{self.dim_index}]:{self.variability.name}({self.reason})"


@dataclass(frozen=True)
class TensorShapeVariability:
    dimensions: Dict[int, DimensionVariability]  # dim_index -> variability
    
    def __repr__(self):
        dims_str = ", ".join(f"{d}:{v.variability.name}" 
                            for d, v in sorted(self.dimensions.items()))
        return f"[{dims_str}]"



class BatchSamplerTransfer:
    
    def __init__(self, batch_sampler):
        self.batch_sampler = batch_sampler
    
    def apply(self, state: TensorShapeVariability) -> TensorShapeVariability:
        """Apply batch sampler constraints to dimension 0."""
        
        # Analyze batch sampler
        variability = self._infer_batch_variability()
        # print("variability: ", variability)
        
        # Update dimension 0 in state
        new_dims = dict(state.dimensions)
        if 0 in new_dims:
            # Confluence: join with existing knowledge
            old_dim0 = new_dims[0]
            new_dims[0] = DimensionVariability(
                0,
                lattice_join(old_dim0.variability, variability),
                f"{old_dim0.reason} ⊔ batch_sampler:{self._reason()}"
            )
        else:
            new_dims[0] = DimensionVariability(0, variability, self._reason())
        
        return TensorShapeVariability(new_dims)
    
    def _infer_batch_variability(self) -> Variability:
        
        
        # print("type(self.batch_sampler) is BatchSampler: ", type(self.batch_sampler) is BatchSampler)
        # Not a standard BatchSampler  unknown
        if type(self.batch_sampler) is BatchSampler:
            return Variability.STATIC

        return Variability.DYNAMIC
    
    def _reason(self) -> str:
        try:
            # drop_last = self.batch_sampler.drop_last
            return f"default_batch_sampler={type(self.batch_sampler) is BatchSampler}"
        except:
            return "custom_batch_sampler"


class CollateFnTransfer:
    
    def __init__(self, collate_fn):
        self.collate_fn = collate_fn
        self.operations = []  # detected operations
    
    def apply(self, state: TensorShapeVariability) -> TensorShapeVariability:
        """Apply collate_fn transformations to non-batch dimensions."""
        
        # Analyze collate_fn AST
        self.operations = self._analyze_collate_ast()
        
        # For each detected operation, apply its transfer function
        result = state
        for op_name, affected_dims, op_variability in self.operations:
            for dim in affected_dims:
                result = self._apply_dim_transfer(result, dim, op_variability, op_name)
        
        return result
    
    def _apply_dim_transfer(
        self, 
        state: TensorShapeVariability, 
        dim: int, 
        variability: Variability, 
        op_name: str
    ) -> TensorShapeVariability:
        """Transfer function for a single dimension-operation pair."""
        
        new_dims = dict(state.dimensions)
        
        if dim in new_dims:
            old_dim = new_dims[dim]
            new_var = lattice_join(old_dim.variability, variability)
            new_dims[dim] = DimensionVariability(
                dim,
                new_var,
                f"{old_dim.reason} ⊔ {op_name}"
            )
        else:
            new_dims[dim] = DimensionVariability(dim, variability, op_name)
        
        return TensorShapeVariability(new_dims)
    
    def _analyze_collate_ast(self) -> list:
        """
        AST analysis to extract transformation operations.
        
        Returns: List of (op_name, affected_dims, variability)
        """
        operations = []
        
        if self.collate_fn is None or self.collate_fn == torch.utils.data.default_collate:
            return operations
        
        try:
            source = inspect.getsource(self.collate_fn)
            tree = ast.parse(textwrap.dedent(source))
        except (OSError, TypeError):
            return operations
        
        # Walk AST and classify operations
        for node in ast.walk(tree):
            if not isinstance(node, ast.Call):
                continue
            
            func_name = self._get_call_name(node)
            if not func_name:
                continue
            
            # Classify and extract affected dimensions
            op_info = self._classify_operation(func_name)
            if op_info:
                operations.append(op_info)
        
        return operations
    
    def _classify_operation(self, func_name: str) -> Optional[Tuple[str, list, Variability]]:
        """
        Classify an operation by its name and extract affected dimensions.
        
        Returns: (op_name, [affected_dims], variability)
        """
        func_lower = func_name.lower()
        
        # Padding operations: affect all spatial dims
        if any(x in func_lower for x in ['pad', 'padding', 'pad_sequence']):
            return (func_name, [1, 2, 3], Variability.DYNAMIC)
        
        # Resizing operations: affect H,W (dims 2,3)
        if any(x in func_lower for x in ['resize',]):
            return (func_name, [2, 3], Variability.DYNAMIC)
        
        # NLP tokenization: affects seq_len
        if any(x in func_lower for x in ['tokenize', 'encode', 'pack_padded', 'tokenizer']):
            return (func_name, [1], Variability.DYNAMIC)
        
        # Reshape with unknown: affects all dims (conservatively)
        if any(x in func_lower for x in ['reshape', 'view', 'flatten']):
            return (func_name, [1, 2, 3], Variability.TOP)
        
        return None
    
    def _get_call_name(self, node: ast.Call) -> Optional[str]:
        if isinstance(node.func, ast.Name):
            return node.func.id
        elif isinstance(node.func, ast.Attribute):
            return node.func.attr
        return None


class DatasetRemainderTransfer:
    
    def __init__(self, dataloader: DataLoader):
        self.dataloader = dataloader
    
    def apply(self, state: TensorShapeVariability) -> TensorShapeVariability:
        """Apply remainder batch constraint."""
        
        remainder_exists, _ = self._check_remainder()
        
        if not remainder_exists:
            return state
        
        # Remainder means batch 0 becomes dynamic
        new_dims = dict(state.dimensions)
        
        if 0 in new_dims:
            old_dim0 = new_dims[0]
            new_dims[0] = DimensionVariability(
                0,
                lattice_join(old_dim0.variability, Variability.STATIC_MAJOR),
                f"{old_dim0.reason} ⊔ remainder_batch"
            )
        else:
            new_dims[0] = DimensionVariability(0, Variability.STATIC_MAJOR, "remainder_batch")
        
        return TensorShapeVariability(new_dims)
    
    def _check_remainder(self) -> Tuple[bool, Optional[int]]:
        """Check if a remainder batch will occur."""
        try:
            if type(self.dataloader.batch_sampler) is BatchSampler:
                dataset_len = len(self.dataloader.dataset)
                batch_size = self.dataloader.batch_size
                drop_last = self.dataloader.drop_last
                
                if drop_last or batch_size is None:
                    return False, None
                
                remainder = dataset_len % batch_size
                return remainder != 0, remainder if remainder != 0 else None
                # return False, None;
            
            return False, None
        except:
            return False, None


class MonotoneFramework:
    
    
    def __init__(self, dataloader: DataLoader):
        self.dataloader = dataloader
        self.transfers = [
            BatchSamplerTransfer(dataloader.batch_sampler),
            CollateFnTransfer(dataloader.collate_fn),
            DatasetRemainderTransfer(dataloader)
        ]
    
    def analyze(self) -> TensorShapeVariability:
        """Run fixed-point iteration to find least fixed point."""
        
        # Initialize: Start with empty state (all dims unknown)
        state = TensorShapeVariability({})
        
        # Fixed-point iteration
        while True:
            old_state = state
            
            # Apply all transfers in sequence
            for transfer in self.transfers:
                state = transfer.apply(state)
            
            # Check convergence (no change = fixed point reached)
            if self._states_equal(old_state, state):
                return state
        
        return state
    
    def _states_equal(self, s1: TensorShapeVariability, s2: TensorShapeVariability) -> bool:
        """Check if two states are equal."""
        dims1 = s1.dimensions
        dims2 = s2.dimensions
        
        if set(dims1.keys()) != set(dims2.keys()):
            return False
        
        for dim in dims1:
            if dims1[dim].variability != dims2[dim].variability:
                return False
        
        return True


# ============================================================================
# DECISION LOGIC: COMPILE STRATEGY SELECTION
# ============================================================================

class CompileStrategy:
    
    def __init__(self, shape_state: TensorShapeVariability, dataloader: DataLoader):
        self.shape_state = shape_state
        self.dataloader = dataloader
    
    def decide(self) -> Tuple[bool, list, bool]:
        
        batch_dynamic = self._decide_batch_dynamic()
        spatial_dynamic = self._decide_spatial_dynamic()
        needs_parallel_exec = self._decide_parallel_exec_needed(batch_dynamic)
        
        return batch_dynamic, spatial_dynamic, needs_parallel_exec
    
    def _decide_batch_dynamic(self) -> bool:
        
        if 0 not in self.shape_state.dimensions:
            return False
        
        dim0_var = self.shape_state.dimensions[0].variability
        return dim0_var in (Variability.DYNAMIC, Variability.TOP)
    
    def _decide_spatial_dynamic(self) -> list:
        
        dynamic_dims = []
        
        for dim in sorted(self.shape_state.dimensions.keys()):
            if dim == 0:  # Skip batch dimension
                continue
            
            dim_var = self.shape_state.dimensions[dim].variability
            if dim_var in (Variability.DYNAMIC, Variability.TOP):
                dynamic_dims.append(dim)
        
        return dynamic_dims
    
    def _decide_parallel_exec_needed(self, batch_dynamic: bool) -> bool:
        try:
            if len(self.shape_state.dimensions) > 0:
                dim_var = self.shape_state.dimensions[0].variability
                return False
            return False
        except:
            return False


# ============================================================================
# PUBLIC API
# ============================================================================

def analyze_dataloader(dataloader: DataLoader) -> Tuple[bool, list, bool]:
    """
    Returns:
        (batch_dynamic, spatial_dynamic_dims, needs_parallel_exec)
    """
    # Run monotone framework analysis
    framework = MonotoneFramework(dataloader)
    shape_state = framework.analyze()
    
    # Decide compilation strategy
    strategy = CompileStrategy(shape_state, dataloader)
    batch_dyn, spatial_dyn, needs_parallel_exec = strategy.decide()
    
    return batch_dyn, spatial_dyn, needs_parallel_exec


def print_analysis_report(dataloader: DataLoader):
    """Pretty-print detailed analysis report."""
    
    print("\n" + "="*80)
    print("DATALOADER SHAPE VARIABILITY ANALYSIS (Formal Lattice-Based)")
    print("="*80)
    
    framework = MonotoneFramework(dataloader)
    shape_state = framework.analyze()
    
    print("\n[Lattice Analysis Results]")
    for dim, dim_var in sorted(shape_state.dimensions.items()):
        status = " Static" if dim_var.variability == Variability.STATIC else \
                 " Dynamic" if dim_var.variability == Variability.DYNAMIC else \
                 "? Unknown"
        print(f"  Dim {dim}: {status}")
        print(f"    Reason: {dim_var.reason}")
    
    strategy = CompileStrategy(shape_state, dataloader)
    batch_dyn, spatial_dyn, needs_parallel_exec = strategy.decide()
    
    print("\n[Compilation Strategy]")
    print(f"  Batch (Dim 0) dynamic? {batch_dyn}")
    print(f"  Spatial dims dynamic? {spatial_dyn}")
    print(f"  parallel_exec warmup needed? {needs_parallel_exec}")
    
    if needs_parallel_exec:
        try:
            remainder = len(dataloader.dataset) % dataloader.batch_size
            print(f"    Remainder batch size: {remainder}")
        except:
            pass
    
    print("="*80 + "\n")