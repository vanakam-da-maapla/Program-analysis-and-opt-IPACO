1.  **Preparation**: Run `python download_data.py` first to ensure all datasets are cached locally. This is especially important if you are running on a cluster node without internet access.
2.  **Offline Benchmarks**:
    * The `run_offline.sh` script automates the execution of `driver_hot_offline.py` across 6 different model/dataset pairs.
    * It uses **Offline Top-2 Profiling**, which assumes you already know the most common input shapes.
    * Results are saved in the `offline_pgo_results/` folder.
3.  **Online Benchmarks**:
    * The `run_online.sh` script automates `driver_hot_online.py`.
    * It uses **True Online Dynamic PGO**, which profiles shapes in real-time and promotes them to the "Hot" path once they hit a specific frequency threshold.
    * Results are saved in the `results_top3/` folder.
4.  **Requirements**: Ensure you have `torch`, `torchvision`, `transformers`, and `datasets` installed in your Python environment. For the shell scripts to work, you may need to run `chmod +x run_offline.sh run_online.sh`.