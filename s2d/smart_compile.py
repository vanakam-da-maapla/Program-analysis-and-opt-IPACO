import torch
import torch._dynamo
import torch._inductor.config as inductor_config
import multiprocessing as mp
import inspect
import ast
import textwrap
import weakref
import os
from typing import Optional, Dict, Tuple, Set, List, Any
from torch.utils.data import DataLoader
from dataLoaderExtractor import find_dataloader_via_dataflow

from dataloader_lattice_analysis import (
    analyze_dataloader,
    print_analysis_report,
    MonotoneFramework
)

inductor_config.fx_graph_cache = True

_COMPILATION_CACHE = weakref.WeakKeyDictionary()

    
# ============================================================================
# parallel_exec WORKER
# ============================================================================

# def parallel_exec_warmup_worker(
#     model_class,
#     state_dict: dict,
#     remainder_batch_size: int,
#     dummy_input,
#     device_str: str
# ):
#     """Pre-compile kernel for remainder batch in isolated process."""
    
#     if mp.current_process().name == 'MainProcess':
#         return
    
#     try:
#         device = torch.device(device_str)
#         model = model_class().to(device)
#         model.load_state_dict(state_dict)
        
#         compiled = torch.compile(model, dynamic=True)
        
#         # Create dummy batch with remainder size
#         if isinstance(dummy_input, torch.Tensor):
#             remainder_batch = torch.randn(
#                 remainder_batch_size,
#                 *dummy_input.shape[1:],
#                 device=device,
#                 dtype=dummy_input.dtype
#             )
#             with torch.no_grad():
#                 compiled(remainder_batch)
        
#         elif isinstance(dummy_input, (list, tuple)):
#             remainder_inputs = []
#             for inp in dummy_input:
#                 if isinstance(inp, torch.Tensor):
#                     remainder_inputs.append(
#                         torch.randn(
#                             remainder_batch_size,
#                             *inp.shape[1:],
#                             device=device,
#                             dtype=inp.dtype
#                         )
#                     )
#                 else:
#                     remainder_inputs.append(inp)
#             with torch.no_grad():
#                 compiled(*remainder_inputs)
        
#         elif isinstance(dummy_input, dict):
#             remainder_dict = {}
#             for key, val in dummy_input.items():
#                 if isinstance(val, torch.Tensor):
#                     remainder_dict[key] = torch.randn(
#                         remainder_batch_size,
#                         *val.shape[1:],
#                         device=device,
#                         dtype=val.dtype
#                     )
#                 else:
#                     remainder_dict[key] = val
#             with torch.no_grad():
#                 compiled(**remainder_dict)
        
#         print(f"[parallel_exec]  Warmup complete: remainder batch size {remainder_batch_size}")
    
#     except Exception as e:
#         print(f"[parallel_exec]  Error: {e}")


def _get_dummy_input(dataloader: DataLoader):
    """Safely extract and clone a dummy input from DataLoader."""
    try:
        batch = next(iter(dataloader))
        
        if isinstance(batch, torch.Tensor):
            return batch.detach().clone().cpu()
        elif isinstance(batch, (list, tuple)):
            return tuple(
                b.detach().clone().cpu() if isinstance(b, torch.Tensor) else b
                for b in batch
            )
        elif isinstance(batch, dict):
            return {
                k: v.detach().clone().cpu() if isinstance(v, torch.Tensor) else v
                for k, v in batch.items()
            }
        
        return batch
    except Exception:
        return None


# ============================================================================
# SMART COMPILE WRAPPER
# ============================================================================

class _ConstraintWrapper(torch.nn.Module):
    
    def __init__(self, core_model):
        super().__init__()
        self.core_model = core_model
        
    def forward(self, x, *args, **kwargs):
        # The constraint Dynamo will see during tracing
        torch._check(x.shape[2] == x.shape[3])
        return self.core_model(x, *args, **kwargs)
    
class SmartCompileWrapper(torch.nn.Module):
    """Applies mark_dynamic on first forward pass."""
    
    def __init__(
        self,
        model: torch.nn.Module,
        batch_dynamic: bool,
        spatial_dynamic: list,
        verbose: bool = False
    ):
        super().__init__()
        self.model = model
        self.compiled_model = torch.compile(model)
        self.batch_dynamic = batch_dynamic
        self.spatial_dynamic = spatial_dynamic
        self.verbose = verbose
        self.first_forward = True
        self._marked_dims = set()
    
    def forward(self, x, *args, **kwargs):
        """Mark dynamic dims on first forward, then execute."""
        
        if self.first_forward:
            if self.verbose:
                print(f"[SmartCompile] First forward pass")
                print(f"   mark_dynamic(x, 0): {self.batch_dynamic}")
                print(f"   mark_dynamic(x, {self.spatial_dynamic}): {len(self.spatial_dynamic) > 0}")
            
            # Mark batch dimension
            if self.batch_dynamic and x.ndim > 0:
                torch._dynamo.mark_dynamic(x, 0)
                self._marked_dims.add(0)
            
            # Mark spatial/sequence dimensions
            for dim in self.spatial_dynamic:
                if dim < x.ndim:
                    torch._dynamo.mark_dynamic(x, dim)
                    self._marked_dims.add(dim)
            
            # # ==========================================================
            # # INJECTING COMPILER CONSTRAINT
            # # ==========================================================
            # if x.ndim >= 4 and 2 in self.spatial_dynamic and 3 in self.spatial_dynamic:
            #     if self.verbose:
            #         print("   Injecting compiler constraint: Dim 2 == Dim 3")
                
            #     # Wrap the model in our new constraint module, and compile that instead!
            #     # Because it inherits from nn.Module, PyTorch accepts this assignment perfectly.
            #     self.compiled_model = torch.compile(_ConstraintWrapper(self.model))
            # # ==========================================================
            
            self.first_forward = False
        
        return self.compiled_model(x, *args, **kwargs)

# ============================================================================
# MAIN API: smart_compile (NO ARGUMENTS EXCEPT MODEL)
# ============================================================================

def smart_compile(model: torch.nn.Module, verbose: bool = True) -> torch.nn.Module:
    
    # prevent recursion in child processes
    if mp.current_process().name != 'MainProcess':
        return model
    
    # Cache check
    if model in _COMPILATION_CACHE:
        if verbose:
            print("[SmartCompile] Model already analyzed. Using cached result.")
        return _COMPILATION_CACHE[model]
    
    # Get caller's frame
    frame = inspect.currentframe().f_back
    
    try:
        # FIND DATALOADER ===
        if verbose:
            print("[SmartCompile] Searching for DataLoader in caller's scope...")
        
        dataloader = find_dataloader_via_dataflow(frame)
        
        if dataloader is None:
            if verbose:
                print("[SmartCompile]  DataLoader not found. Using torch.compile()")
            compiled = torch.compile(model)
            _COMPILATION_CACHE[model] = compiled
            return compiled

        
        if verbose:
            print(f"[SUCCESS] DataLoader Object Found via BFS!")
            print(f"   ↳ Batch Size: {dataloader.batch_size}")
            print(f"   ↳ Dataset Type: {type(dataloader.dataset).__name__}")

        #
        if verbose:
            print("[SmartCompile] Running lattice-based shape analysis...")
        
        batch_dynamic, spatial_dynamic, needs_parallel_exec = analyze_dataloader(dataloader)
        
        # File writing
        if verbose:
            # -----------------------------------------------------------------------------
            # FILE LOGGING: Append the analyzed dynamic configurations to the benchmark log
            # -----------------------------------------------------------------------------
            try:
                with open("benchmark_results.txt", "a", encoding="utf-8") as f:
                    f.write(f"\n[SmartCompile Analysis -> {model.__class__.__name__}]\n")
                    
                    # Fetch lattice dimensions for detailed logging of what is changing
                    shape_state = MonotoneFramework(dataloader).analyze()
                    changing_dims = []
                    
                    f.write("   Lattice Dimension States:\n")
                    for dim, dim_var in sorted(shape_state.dimensions.items()):
                        f.write(f"      Dim {dim}: {dim_var.variability.name} (Reason: {dim_var.reason})\n")
                        if dim_var.variability.name in ("DYNAMIC", "TOP"):
                            changing_dims.append(dim)
                    
                    f.write(f"   Dynamically Changing Dims: {changing_dims if changing_dims else 'None'}\n")
                    f.write(f"   Evaluated Logic:\n")
                    f.write(f"      * batch_dynamic   = {batch_dynamic}\n")
                    f.write(f"      * spatial_dynamic = {spatial_dynamic}\n")
                    f.write(f"      * needs_parallel_exec   = {needs_parallel_exec}\n")
                    f.write("-" * 80 + "\n")
            except Exception as e:
                pass # Failsafe to ensure logging errors don't crash the compiler
            # -----------------------------------------------------------------------------

        if verbose:
            print_analysis_report(dataloader)
            print(f"[SmartCompile] Decision:")
            print(f"  batch_dynamic = {batch_dynamic}")
            print(f"  spatial_dynamic = {spatial_dynamic}")
            print(f"  needs_parallel_exec = {needs_parallel_exec}")
        
        # CREATE WRAPPER ===
        wrapped = SmartCompileWrapper(
            model,
            batch_dynamic=batch_dynamic,
            spatial_dynamic=spatial_dynamic,
            verbose=verbose
        )
        
        # LAUNCH parallel_exec (if needed) ===
        if needs_parallel_exec:
            if verbose:
                print("[SmartCompile] Launching parallel_exec for remainder batch pre-warming...")
            
            # try:
            #     remainder_size = len(dataloader.dataset) % dataloader.batch_size
            #     dummy_input = _get_dummy_input(dataloader)
                
            #     if dummy_input is not None:
            #         device_str = str(next(model.parameters()).device)
                    
            #         ctx = mp.get_context('spawn')
            #         parallel_exec = ctx.Process(
            #             target=parallel_exec_warmup_worker,
            #             args=(
            #                 type(model),
            #                 model.state_dict(),
            #                 remainder_size,
            #                 dummy_input,
            #                 device_str
            #             ),
            #             daemon=True,
            #             name="SmartCompileparallel_exec"
            #         )
            #         parallel_exec.start()
                    
            #         if verbose:
            #             print(f"[SmartCompile]  parallel_exec started (PID={parallel_exec.pid})")
            #     else:
            #         if verbose:
            #             print("[SmartCompile]  Could not extract dummy input; skipping parallel_exec")
            
            # except Exception as e:
            #     if verbose:
            #         print(f"[SmartCompile]  parallel_exec launch failed: {e}")
        
        _COMPILATION_CACHE[model] = wrapped
        
        if verbose:
            print("[SmartCompile]  Compilation complete!")
        
        return wrapped
    
    except Exception as e:
        if verbose:
            print(f"[SmartCompile]  Analysis failed ({e}); falling back to torch.compile()")
        
        compiled = torch.compile(model)
        _COMPILATION_CACHE[model] = compiled
        return compiled
    
    finally:
        del frame  # Clean up frame reference


if __name__ == "__main__":
    import logging
    logging.basicConfig(level=logging.INFO)
    
    from torch.utils.data import TensorDataset
    import torchvision.models as models
    
    print("\n" + "="*80)
    print("SmartCompile: Introspective Analysis Example")
    print("="*80)
    
    # Create dataset and dataloader
    data = torch.randn(97, 3, 32, 32)
    labels = torch.randint(0, 10, (97,))
    dataset = TensorDataset(data, labels)
    dataloader = DataLoader(dataset, batch_size=32, drop_last=False)
    
    # Create model
    model = models.resnet18(num_classes=10)
    model.eval()
    
    # Compile with ONLY the model argument
    compiled = smart_compile(model, verbose=False)
    
    # print(f"\n Model compiled: {compiled}\n")
    
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    with torch.no_grad():
        for x, y in dataloader:
                y = y.to(device)
                output = compiled(x)
    
    print(f" Forward pass successful! Output shape: {output.shape}\n")