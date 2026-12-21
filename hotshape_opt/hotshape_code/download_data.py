#!/usr/bin/env python3
"""
build_caches.py — Run this on the LOGIN NODE to populate offline caches.
"""
from datasets import load_dataset
from torchvision import datasets

print("1/5: Downloading GLUE: MRPC...")
load_dataset("glue", "mrpc")

print("2/5: Downloading GLUE: QNLI...")
load_dataset("glue", "qnli")

print("3/5: Downloading CIFAR-10...")
datasets.CIFAR10(root="./data", download=True)

print("4/5: Downloading FashionMNIST...")
datasets.FashionMNIST(root="./data", download=True)

print("\n✅ All caches populated! It is now safe to submit your Slurm job to the offline compute nodes.")