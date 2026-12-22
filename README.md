# Program Analysis and Compiler Optimization: LLVM and PyTorch 2

LLVM analysis passes, plus a study of how to cut recompilation and runtime overhead in `torch.compile`.

Coursework for **CS5863**, IIT Hyderabad.

## Project: optimizing `torch.compile`
Team: Atreay Kukanur, Atharva Kale, Shanmugavignesh.

| Component | Idea |
|---|---|
| [`s2d/`](s2d/) | Static analysis of the `DataLoader` predicts which input dimensions will change, and marks them dynamic early |
| [`hotshape_opt/`](hotshape_opt/) | Profile-guided routing: frequent input shapes get specialized code, rare ones a generic fallback |
| [`CPU_mem_opt/`](CPU_mem_opt/) | Compares NCHW and NHWC memory layouts on CPU |

### Selected results
- **Static-to-dynamic:** up to 2.1x faster in some runs (for example ResNet50 with a custom batch sampler and collate function).
- **Trade-off:** in longer runs DenseNet121 slowed to 0.88x, because generic code costs more on every execution.
- **Memory layout:** up to 1.2x inference speedup at batch sizes 1–2.

Full method and tables: [`report.pdf`](report.pdf).

## Assignments
| Assignment | What it does | Concepts |
|---|---|---|
| [0: LLVM IR study](assignments/assignment_0/) | Maps LLVM IR instructions back to the C source that produced them | IR reading |
| [1: Constant propagation](assignments/assignment_1-constant_propagation/) | LLVM pass that tracks which values are known constants | Dataflow analysis |
| [2: May-alias analysis](assignments/assignment_2/) | Intra-procedural, flow-sensitive pass reporting which pointers may refer to the same object | Pointer analysis |
| [Lab: CUDA synchronization profiler](assignments/assignment_lab/) | LLVM pass that finds barriers and memory fences in GPU kernels and checks whether they sit in loops or conditionals | Loop info, post-dominators, NVVM IR |
| [Lab practice](assignments/assignment_lab_practice/) | Practice call-site pass and CUDA test programs | LLVM pass basics |

## Run the static-to-dynamic optimizer
```bash
pip install torch torchvision
cd s2d
python smart_compile.py
```
To use it on your own model, wrap it with `smart_compile(model)`. See [`s2d/README.md`](s2d/README.md).

**Skills:** LLVM passes, dataflow analysis, PyTorch 2 / TorchDynamo, profile-guided optimization, benchmarking
