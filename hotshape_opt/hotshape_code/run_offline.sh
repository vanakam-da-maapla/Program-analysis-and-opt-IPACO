#!/bin/bash

# Exit immediately if a command exits with a non-zero status
set -e

# Define the python script and the output folder
SCRIPT_NAME="driver_hot_offline.py"
RESULTS_DIR="offline_pgo_results"

# Create the results directory (the -p flag ensures it doesn't error if it already exists)
mkdir -p "$RESULTS_DIR"

echo "=================================================================="
echo "  IPACO COMPREHENSIVE BENCHMARK SUITE - BATCH EXECUTION"
echo "  Architecture: V1 (Offline Top-2 Profile-Guided Optimization)"
echo "  Target Script: $SCRIPT_NAME"
echo "  Output Directory: ./$RESULTS_DIR/"
echo "=================================================================="
echo ""

# ---------------------------------------------------------
# NLP MODELS
# ---------------------------------------------------------
echo ">>> [1/6] Starting NLP: Tiny-BERT on SST-2 ..."
python $SCRIPT_NAME --task nlp --model tiny-bert --dataset sst2 --fraction 0.1 2>&1 | tee "$RESULTS_DIR/tiny-bert_sst2.txt"

echo ">>> [2/6] Starting NLP: DistilBERT on MRPC ..."
python $SCRIPT_NAME --task nlp --model distilbert --dataset mrpc --fraction 0.1 2>&1 | tee "$RESULTS_DIR/distilbert_mrpc.txt"

echo ">>> [3/6] Starting NLP: ALBERT on QNLI ..."
python $SCRIPT_NAME --task nlp --model albert --dataset qnli --fraction 0.1 2>&1 | tee "$RESULTS_DIR/albert_qnli.txt"

# ---------------------------------------------------------
# VISION MODELS
# ---------------------------------------------------------
echo ">>> [4/6] Starting Vision: SqueezeNet on Fashion-MNIST ..."
python $SCRIPT_NAME --task vision --model squeezenet --dataset fashion_mnist --fraction 0.1 2>&1 | tee "$RESULTS_DIR/squeezenet_fashion_mnist.txt"

echo ">>> [5/6] Starting Vision: MobileNet-v3 on CIFAR-10 ..."
python $SCRIPT_NAME --task vision --model mobilenet --dataset cifar10 --fraction 0.1 2>&1 | tee "$RESULTS_DIR/mobilenet_cifar10.txt"

echo ">>> [6/6] Starting Vision: ResNet-18 on Oxford Pets ..."
python $SCRIPT_NAME --task vision --model resnet18 --dataset oxford_pets --fraction 0.1 2>&1 | tee "$RESULTS_DIR/resnet18_oxford_pets.txt"

echo ""
echo "=================================================================="
echo "  BATCH EXECUTION COMPLETE!"
echo "  All results have been safely stored in the '$RESULTS_DIR' folder."
echo "=================================================================="