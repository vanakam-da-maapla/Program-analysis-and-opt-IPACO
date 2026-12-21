#!/usr/bin/env python3
"""
cmds: python driver_massive.py --task nlp --model distilbert --dataset qnli
"""

from __future__ import annotations
import argparse
import logging
import random
import time
from typing import Any, Dict, List
from collections import Counter
import copy
import os
import shutil

import torch


# SETUP


if torch.cuda.is_available(): DEVICE = "cuda"         
elif hasattr(torch.backends, "mps") and torch.backends.mps.is_available(): DEVICE = "mps"          
else: DEVICE = "cpu"          

shutil.rmtree("/tmp/torchinductor_" + os.environ.get("USER", ""), ignore_errors=True)
torch._dynamo.reset()

logging.getLogger("transformers").setLevel(logging.ERROR)
logging.getLogger("datasets").setLevel(logging.ERROR)

from hot_analyzer_offine import PGORouter

# NLP


def get_nlp_dataset(dataset_name: str, fraction: float) -> List[Dict[str, Any]]:
    from datasets import load_dataset
    from transformers import AutoTokenizer

    pct = int(fraction * 100)
    print(f"  [Dataset] Downloading NLP Task: {dataset_name.upper()} (first {pct}%) ...")
    tok = AutoTokenizer.from_pretrained("bert-base-uncased")
    
    ds = load_dataset("glue", dataset_name, split=f"train[:{pct}%]")

    batches = []
    for item in ds:
        # MRPC and QNLI use different text columns than SST-2
        text = item.get("sentence") or item.get("question") or item.get("sentence1")
        
        enc = tok(text, truncation=True, max_length=128, padding=False, return_tensors="pt")

        # Strip token_type_ids for DistilBERT/ALBERT compatibility 
        if "token_type_ids" in enc:
            del enc["token_type_ids"]

        enc_gpu = {k: v.to(DEVICE) if isinstance(v, torch.Tensor) else v for k, v in enc.items()}
        batches.append(enc_gpu)
    
    random.shuffle(batches);
    return batches

def get_nlp_model(model_name: str):
    print(f"  [Model] Building NLP Architecture: {model_name.upper()} ...")
    if model_name == "tiny-bert":
        from transformers import BertModel, BertConfig
        return BertModel(BertConfig(vocab_size=30522, hidden_size=128, num_hidden_layers=2, num_attention_heads=2)).eval().to(DEVICE)
    elif model_name == "distilbert":
        from transformers import DistilBertModel, DistilBertConfig
        return DistilBertModel(DistilBertConfig(vocab_size=30522, dim=128, n_layers=2, n_heads=2)).eval().to(DEVICE)
    elif model_name == "albert":
        from transformers import AlbertModel, AlbertConfig
        return AlbertModel(AlbertConfig(vocab_size=30522, hidden_size=128, num_hidden_layers=2, num_attention_heads=2)).eval().to(DEVICE)


# VISION


def get_vision_dataset(dataset_name: str, fraction: float) -> List[Dict[str, Any]]:
    from torchvision import datasets, transforms
    pct = int(fraction * 100)
    print(f"  [Dataset] Downloading Vision Task: {dataset_name.upper()} (first {pct}%) ...")
    
    if dataset_name == "oxford_pets":
        ds = datasets.OxfordIIITPet(root="./data", download=True, transform=transforms.ToTensor())
    elif dataset_name == "cifar10":
        ds = datasets.CIFAR10(root="./data", download=True, train=True, transform=transforms.ToTensor())
    elif dataset_name == "fashion_mnist":
        ds = datasets.FashionMNIST(root="./data", download=True, train=True, transform=transforms.ToTensor())
    elif dataset_name == "food101":
        ds = datasets.Food101(root="./data", download=True, split='train', transform=transforms.ToTensor())
    elif dataset_name == "caltech101":
        ds = datasets.Caltech101(root="./data", download=True, transform=transforms.ToTensor())

    target_samples = int(len(ds) * fraction)
    batches = []
    
    for i in range(target_samples):
        img, label = ds[i]
        
        # True Dynamic Aspect Ratios: Scales the short edge to 224, 
        # allowing the long edge to remain its natural, unassumed length.
        img_r = transforms.Resize(224, antialias=True)(img)
        
        if img_r.shape[0] == 1: img_r = img_r.expand(3, -1, -1)
        elif img_r.shape[0] == 4: img_r = img_r[:3]
        
        # VRAM CACHE: Loaded directly to GPU
        tensor = img_r.unsqueeze(0).to(DEVICE)
        batches.append({"image": tensor, "_label": label})
    
    random.shuffle(batches);
    return batches

def get_vision_model(model_name: str):
    print(f"  [Model] Building Vision Architecture: {model_name.upper()} ...")
    if model_name == "resnet18":
        from torchvision.models import resnet18
        return resnet18(weights=None).eval().to(DEVICE)
    elif model_name == "mobilenet":
        from torchvision.models import mobilenet_v3_small
        return mobilenet_v3_small(weights=None).eval().to(DEVICE)
    elif model_name == "squeezenet":
        from torchvision.models import squeezenet1_0
        return squeezenet1_0(weights=None).eval().to(DEVICE)


# COMPILATION COUNTER


def _read_counter() -> int:
    try:
        c = torch._dynamo.utils.counters
        if "frames" in c and "ok" in c["frames"]: return int(c["frames"]["ok"])
        if "stats" in c and "frames_compiled" in c["stats"]: return int(c["stats"]["frames_compiled"])
    except AttributeError: pass
    return 0

def reset_compilation_counter():
    torch._dynamo.reset()
    try:
        c = torch._dynamo.utils.counters
        for section in ("frames", "stats", "inductor", "aot_autograd"):
            if section in c: c[section].clear()
    except AttributeError: pass

def count_compilations() -> int:
    return _read_counter()

def snapshot_compilations() -> int:
    return _read_counter()


# EXECUTION ENGINES 


def run_standard(model, batches: List[Dict], model_type: str) -> Dict:
    reset_compilation_counter()
    compiled = torch.compile(model, dynamic=None, fullgraph=False)
    
    pure_inference_time = 0.0
    compilation_tax = 0.0

    for idx, batch in enumerate(batches):
        inputs = {k: v for k, v in batch.items() if not k.startswith("_")} if model_type == "nlp" else batch["image"]
        before = snapshot_compilations()

        if DEVICE == "cuda": torch.cuda.synchronize()
        t0 = time.perf_counter()

        with torch.no_grad():
            if model_type == "nlp": compiled(**inputs)
            else: compiled(inputs)

        if DEVICE == "cuda": torch.cuda.synchronize()
        t1 = time.perf_counter()

        after = snapshot_compilations()
        delta = max(0, after - before)
        step_time = t1 - t0
        
        if delta > 0: compilation_tax += step_time
        else: pure_inference_time += step_time

    return {"compilations": count_compilations(), "compilation_tax": compilation_tax, "pure_infer_time": pure_inference_time, "total_time": compilation_tax + pure_inference_time}

def run_optimized(model, batches: List[Dict], model_type: str) -> Dict:
    reset_compilation_counter()
    
    # Phase 1: Offline Top-2 Profiling
    shape_counter = Counter()
    for batch in batches:
        shape_counter[tuple(batch["input_ids"].shape if model_type == "nlp" else batch["image"].shape)] += 1
    
    target_hot_shapes = {shape for shape, count in shape_counter.most_common(2)}
    
    # Phase 2: Dual-Engine PGO
    dims_to_map = [1] if model_type == "nlp" else [2, 3]
    router = PGORouter(dims_to_map=dims_to_map, target_hot_shapes=target_hot_shapes)

    model_cold = copy.deepcopy(model)
    model_hot  = copy.deepcopy(model)

    compiled_cold = torch.compile(model_cold, dynamic=True, fullgraph=False)
    compiled_hot  = torch.compile(model_hot, dynamic=False, fullgraph=False)
    
    pure_inference_time = 0.0
    compilation_tax = 0.0

    for idx, batch in enumerate(batches):
        inputs = {k: v for k, v in batch.items() if not k.startswith("_")} if model_type == "nlp" else batch["image"]
        route_path = router.route_tensor(inputs) if model_type == "nlp" else router.route_tensor({"image": inputs})
        before = snapshot_compilations()

        if DEVICE == "cuda": torch.cuda.synchronize()
        t0 = time.perf_counter()

        with torch.no_grad():
            if route_path == "HOT":
                if model_type == "nlp": compiled_hot(**inputs)
                else: compiled_hot(inputs)
            else:
                if model_type == "nlp": compiled_cold(**inputs)
                else: compiled_cold(inputs)

        if DEVICE == "cuda": torch.cuda.synchronize()
        t1 = time.perf_counter()

        after = snapshot_compilations()
        delta = max(0, after - before)
        step_time = t1 - t0
        
        if delta > 0: compilation_tax += step_time
        else: pure_inference_time += step_time

    return {"compilations": count_compilations(), "compilation_tax": compilation_tax, "pure_infer_time": pure_inference_time, "total_time": compilation_tax + pure_inference_time}

def print_comparison(std: Dict, opt: Dict, task: str, model_name: str, dataset_name: str):
    speedup = std["pure_infer_time"] / max(opt["pure_infer_time"], 0.001)
    print(f"\n{'═'*70}")
    print(f" {task.upper()} | Model: {model_name} | Data: {dataset_name}")
    print(f"{'═'*70}")
    print(f"  {'Metric':<30} {'Default':>15} {'Two-Phase PGO':>20}")
    print(f"  {'─'*30} {'─'*15} {'─'*20}")
    print(f"  {'Compilations':<30} {std['compilations']:>15} {opt['compilations']:>20}")
    print(f"  {'Total Exec Time (s)':<30} {std['total_time']:>15.3f} {opt['total_time']:>20.3f}")
    print(f"  {'Inference Speedup':<30} {'1.00x':>15} {speedup:>19.2f}x")
    print(f"{'═'*70}\n")


# MAIN 


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--task", choices=["nlp", "vision"], required=True)
    parser.add_argument("--model", type=str, required=True)
    parser.add_argument("--dataset", type=str, required=True)
    parser.add_argument("--fraction", type=float, default=0.5)
    args = parser.parse_args()

    print("=" * 70)
    print(f" Comprehensive Benchmarking Suite")
    print("=" * 70)

    if args.task == "nlp":
        model = get_nlp_model(args.model)
        batches = get_nlp_dataset(args.dataset, args.fraction)
    else:
        model = get_vision_model(args.model)
        batches = get_vision_dataset(args.dataset, args.fraction)

    print("\n  [Execution] Running Baseline (Default) ...")
    torch.compiler.reset()
    std_result = run_standard(model, batches, model_type=args.task)

    print("  [Execution] Running IPACO Top-2 PGO ...")
    torch.compiler.reset()
    opt_result = run_optimized(model, batches, model_type=args.task)

    print_comparison(std_result, opt_result, args.task, args.model, args.dataset)

if __name__ == "__main__":
    main()