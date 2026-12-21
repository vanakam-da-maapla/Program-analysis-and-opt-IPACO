import torch
from typing import Dict, Any, Tuple, List, Set

class PGORouter:
    def __init__(self, dims_to_map: List[int], target_hot_shapes: Set[Tuple[int, ...]]):
        """
        STRICT TOP-K ROUTER
        Only allows the shapes in target_hot_shapes to pass to the Fast Engine.
        Everything else is forced to be symbolic.
        """
        self.dims_to_map = dims_to_map
        self.target_hot_shapes = target_hot_shapes
        self.hot_hits = 0
        self.cold_hits = 0

    def route_tensor(self, tensor_dict: Dict[str, Any]) -> str:
        primary_tensor = None
        for v in tensor_dict.values():
            if isinstance(v, torch.Tensor):
                primary_tensor = v
                break
        
        if primary_tensor is None:
            return "COLD"

        current_shape = tuple(primary_tensor.shape)

        # THE STRICT GATES 
        if current_shape in self.target_hot_shapes:
            self.hot_hits += 1
            return "HOT"
        else:
            self.cold_hits += 1
            
            # Apply dynamic symbols to protect the JIT compiler
            for name, tensor in tensor_dict.items():
                if not isinstance(tensor, torch.Tensor):
                    continue
                for dim_idx in self.dims_to_map:
                    if dim_idx >= len(tensor.shape): continue
                    try:
                        torch._dynamo.mark_dynamic(tensor, dim_idx)
                    except Exception:
                        pass
            return "COLD"
            
    def print_routing_stats(self):
        print(f"\n  [Router Stats] Locked Target Shapes : {self.target_hot_shapes}")
        print(f"  [Router Stats] Hot Route (Fast C++)   : {self.hot_hits} samples")
        print(f"  [Router Stats] Cold Route (Symbolic)  : {self.cold_hits} samples")