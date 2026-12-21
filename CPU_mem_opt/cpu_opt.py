import torch
import torch.nn as nn
import torch.optim as optim
from torchvision import datasets, transforms, models
from torch.utils.data import DataLoader
import torch._dynamo
import torch._dynamo.eval_frame as ef
from PIL import Image
import os
import time
import gc
import matplotlib.pyplot as plt
import matplotlib.gridspec as gridspec
import numpy as np

# CONFIG
device = "cpu"
print(f"Device: {device}")

transform = transforms.Compose([
    transforms.Resize((224, 224)),
    transforms.ToTensor(),
])

train_data = datasets.ImageFolder("data/train", transform=transform)
val_data   = datasets.ImageFolder("data/val",   transform=transform)

train_loader = DataLoader(train_data, batch_size=4, shuffle=True)

# MODELS
def get_resnet18():
    m = models.resnet18(weights=None)
    m.fc = nn.Linear(m.fc.in_features, 2)
    return m

def get_resnet34():
    m = models.resnet34(weights=None)
    m.fc = nn.Linear(m.fc.in_features, 2)
    return m

def get_mobilenet():
    m = models.mobilenet_v2(weights=None)
    m.classifier[1] = nn.Linear(m.classifier[1].in_features, 2)
    return m

MODELS = {
    "ResNet18":   get_resnet18,
    "ResNet34":   get_resnet34,
    "MobileNetV2": get_mobilenet,
}

BATCH_SIZES = [1, 2, 4, 8, 16, 32, 64, 128]

# HELPERS
def get_cache_size(model):
    try:
        code = model.forward.__code__
        return len(ef._debug_get_cache_entry_list(code))
    except:
        return 0

def load_batch(folder, bs):
    files = sorted(os.listdir(folder))[:bs]
    imgs  = []
    for f in files:
        img = Image.open(os.path.join(folder, f)).convert("RGB")
        imgs.append(transform(img))
    return torch.stack(imgs)

def median_time(fn, x, n=5):
    """Warmup + median timing."""
    mode = torch.inference_mode if hasattr(torch, 'inference_mode') \
           else torch.no_grad
    with torch.no_grad():
        for _ in range(2):
            fn(x)
    times = []
    with torch.no_grad():
        for _ in range(n):
            if device == "cuda":
                torch.cuda.synchronize()
            t0 = time.perf_counter()
            fn(x)
            if device == "cuda":
                torch.cuda.synchronize()
            t1 = time.perf_counter()
            times.append((t1 - t0) * 1000)
    return sorted(times)[n // 2]

# TRAINING
def run_training(model_fn, channels_last=False, n_steps=15):
    """
    Train for n_steps, return:
      first_step_ms  — compile + first forward/backward
      avg_step_ms    — steady state
      recompilations
    """
    torch._dynamo.reset()
    gc.collect()

    model     = model_fn().to(device).train()
    fmt_label = "channels_last" if channels_last else "channels_first"

    if channels_last:
        model = model.to(memory_format=torch.channels_last)

    compiled  = torch.compile(model)
    optimizer = optim.Adam(model.parameters(), lr=1e-3)
    criterion = nn.CrossEntropyLoss()

    first_step_ms = None
    step_times    = []
    recompiles    = 0

    for i, (x, y) in enumerate(train_loader):
        x, y = x.to(device), y.to(device)

        if channels_last:
            x = x.to(memory_format=torch.channels_last)

        before = get_cache_size(model)

        if device == "cuda":
            torch.cuda.synchronize()
        t0 = time.perf_counter()

        optimizer.zero_grad()
        out  = compiled(x)
        loss = criterion(out, y)
        loss.backward()
        optimizer.step()

        if device == "cuda":
            torch.cuda.synchronize()
        t1 = time.perf_counter()

        ms = (t1 - t0) * 1000

        if first_step_ms is None:
            first_step_ms = ms
        else:
            step_times.append(ms)

        after = get_cache_size(model)
        if after > before:
            recompiles += 1

        if i >= n_steps:
            break

    avg_ms = sum(step_times) / len(step_times) if step_times else 0
    return first_step_ms, avg_ms, recompiles


# INFERENCE
def run_inference(model_fn, channels_last=False):
    """
    Run inference across BATCH_SIZES.
    Returns dict: bs -> median_ms, and recompile_count.
    """
    torch._dynamo.reset()
    gc.collect()

    model = model_fn().to(device).eval()

    if channels_last:
        model = model.to(memory_format=torch.channels_last)

    compiled   = torch.compile(model)
    times      = {}
    recompiles = 0

    # Increase limit so we don't hit eager fallback
    torch._dynamo.config.recompile_limit = 256

    for bs in BATCH_SIZES:
        try:
            x = load_batch("data/val/cats", bs).to(device)

            if channels_last:
                x = x.to(memory_format=torch.channels_last)

            before = get_cache_size(model)
            t      = median_time(compiled, x)
            after  = get_cache_size(model)

            times[bs] = t
            if after > before:
                recompiles += 1

        except Exception as e:
            print(f"  inference bs={bs} error: {e}")
            times[bs] = None

    return times, recompiles


# RUN ALL EXPERIMENTS
print("\n" + "="*60)
print("CHANNELS LAST vs CHANNELS FIRST — 3 MODELS")
print("="*60)

train_results = {}   # (model, layout) -> (first_ms, avg_ms, recompiles)
infer_results = {}   # (model, layout) -> {bs: ms}
infer_recompiles = {}

for model_name, model_fn in MODELS.items():
    for channels_last in [False, True]:
        layout = "CL" if channels_last else "CF"
        key    = (model_name, layout)
        label  = f"{model_name} [{layout}]"

        print(f"\n── {label} ──")

        # Training
        print(f"  Training...")
        first, avg, recomp = run_training(
            model_fn, channels_last=channels_last
        )
        train_results[key] = (first, avg, recomp)
        print(f"  First step: {first:.1f}ms  "
              f"Avg: {avg:.3f}ms  Recompiles: {recomp}")

        # Inference
        print(f"  Inference...")
        times, recomp_inf = run_inference(
            model_fn, channels_last=channels_last
        )
        infer_results[key]    = times
        infer_recompiles[key] = recomp_inf
        print(f"  Inference recompilations: {recomp_inf}")
        for bs, t in times.items():
            if t:
                print(f"    bs={bs}: {t:.2f}ms")


# PLOTTING
fig = plt.figure(figsize=(20, 16))
fig.suptitle(
    "Channels-Last vs Channels-First: Training & Inference Analysis\n"
    f"Device: {device.upper()}",
    fontsize=16, fontweight='bold', y=0.98
)

gs = gridspec.GridSpec(3, 3, figure=fig,
                        hspace=0.45, wspace=0.35)

colors = {
    "CF": "#2196F3",   # blue  = channels_first
    "CL": "#FF5722",   # red   = channels_last
}

model_names = list(MODELS.keys())


# ── Row 0: Training first step (compile time) ────────────────
ax_compile = fig.add_subplot(gs[0, :])
x_pos   = np.arange(len(model_names))
width   = 0.35

cf_first = [train_results[(m, "CF")][0] for m in model_names]
cl_first = [train_results[(m, "CL")][0] for m in model_names]

bars_cf = ax_compile.bar(x_pos - width/2, cf_first, width,
                          label="Channels-First (NCHW)",
                          color=colors["CF"], alpha=0.85)
bars_cl = ax_compile.bar(x_pos + width/2, cl_first, width,
                          label="Channels-Last (NHWC)",
                          color=colors["CL"], alpha=0.85)

# Annotate bars with values
for bar in bars_cf:
    h = bar.get_height()
    ax_compile.text(bar.get_x() + bar.get_width()/2, h + 20,
                    f'{h:.0f}ms', ha='center', va='bottom',
                    fontsize=9, color=colors["CF"])

for bar in bars_cl:
    h = bar.get_height()
    ax_compile.text(bar.get_x() + bar.get_width()/2, h + 20,
                    f'{h:.0f}ms', ha='center', va='bottom',
                    fontsize=9, color=colors["CL"])

ax_compile.set_title("Training — First Step Time (Compile + Execute)",
                     fontsize=13, fontweight='bold')
ax_compile.set_xticks(x_pos)
ax_compile.set_xticklabels(model_names, fontsize=11)
ax_compile.set_ylabel("Time (ms)")
ax_compile.legend(fontsize=10)
ax_compile.grid(axis='y', alpha=0.3)


# ── Row 1: Training avg step time ────────────────────────────
ax_avg = fig.add_subplot(gs[1, :2])

cf_avg = [train_results[(m, "CF")][1] for m in model_names]
cl_avg = [train_results[(m, "CL")][1] for m in model_names]

bars_cf2 = ax_avg.bar(x_pos - width/2, cf_avg, width,
                       color=colors["CF"], alpha=0.85,
                       label="Channels-First")
bars_cl2 = ax_avg.bar(x_pos + width/2, cl_avg, width,
                       color=colors["CL"], alpha=0.85,
                       label="Channels-Last")

for bar in bars_cf2:
    h = bar.get_height()
    ax_avg.text(bar.get_x() + bar.get_width()/2, h + 0.5,
                f'{h:.1f}', ha='center', va='bottom', fontsize=9)

for bar in bars_cl2:
    h = bar.get_height()
    ax_avg.text(bar.get_x() + bar.get_width()/2, h + 0.5,
                f'{h:.1f}', ha='center', va='bottom', fontsize=9)

ax_avg.set_title("Training — Avg Step Time (Steady State)",
                 fontsize=12, fontweight='bold')
ax_avg.set_xticks(x_pos)
ax_avg.set_xticklabels(model_names, fontsize=10)
ax_avg.set_ylabel("Time (ms)")
ax_avg.legend(fontsize=9)
ax_avg.grid(axis='y', alpha=0.3)


# ── Row 1 col 2: Speedup bar (CL vs CF training) ─────────────
ax_speedup_train = fig.add_subplot(gs[1, 2])

speedups = [cf / cl if cl > 0 else 1
            for cf, cl in zip(cf_avg, cl_avg)]
bar_colors = ["#4CAF50" if s >= 1 else "#F44336" for s in speedups]

bars_sp = ax_speedup_train.bar(model_names, speedups,
                                color=bar_colors, alpha=0.85)
ax_speedup_train.axhline(y=1.0, color='black',
                          linestyle='--', linewidth=1.5,
                          label='No difference')

for bar, sp in zip(bars_sp, speedups):
    ax_speedup_train.text(
        bar.get_x() + bar.get_width()/2,
        bar.get_height() + 0.01,
        f'{sp:.2f}x', ha='center', va='bottom',
        fontsize=10, fontweight='bold'
    )

ax_speedup_train.set_title("Training Speedup\n(CF time / CL time)",
                             fontsize=11, fontweight='bold')
ax_speedup_train.set_ylabel("Speedup (>1 = CL faster)")
ax_speedup_train.set_ylim(0, max(speedups) * 1.25)
ax_speedup_train.legend(fontsize=8)
ax_speedup_train.grid(axis='y', alpha=0.3)


# ── Row 2: Inference time vs batch size (one plot per model) ──
for col, model_name in enumerate(model_names):
    ax = fig.add_subplot(gs[2, col])

    cf_times = infer_results.get((model_name, "CF"), {})
    cl_times = infer_results.get((model_name, "CL"), {})

    bs_valid = [bs for bs in BATCH_SIZES
                if cf_times.get(bs) and cl_times.get(bs)]
    cf_vals  = [cf_times[bs] for bs in bs_valid]
    cl_vals  = [cl_times[bs] for bs in bs_valid]

    ax.plot(bs_valid, cf_vals, 'o-',
            color=colors["CF"], linewidth=2,
            markersize=5, label="Channels-First")
    ax.plot(bs_valid, cl_vals, 's-',
            color=colors["CL"], linewidth=2,
            markersize=5, label="Channels-Last")

    # Shade the region where CL is faster
    for i in range(len(bs_valid)):
        cf, cl = cf_vals[i], cl_vals[i]
        color  = "#4CAF5033" if cl < cf else "#F4433633"
        ax.axvspan(
            bs_valid[i] - 0.5 if i == 0 else
            (bs_valid[i] + bs_valid[i-1]) / 2,
            (bs_valid[i] + bs_valid[i+1]) / 2 if i < len(bs_valid)-1
            else bs_valid[i] + 0.5,
            alpha=0.15,
            color="#4CAF50" if cl < cf else "#F44336"
        )

    ax.set_title(f"{model_name}\nInference Time vs Batch Size",
                 fontsize=11, fontweight='bold')
    ax.set_xlabel("Batch Size")
    ax.set_ylabel("Time (ms)")
    ax.set_xscale("log", base=2)
    ax.set_xticks(bs_valid)
    ax.set_xticklabels(bs_valid, fontsize=8)
    ax.legend(fontsize=8)
    ax.grid(alpha=0.3)

    # Add speedup annotations at each batch size
    for bs, cf, cl in zip(bs_valid, cf_vals, cl_vals):
        sp = cf / cl
        ax.annotate(
            f'{sp:.2f}x',
            xy=(bs, min(cf, cl)),
            xytext=(0, -18),
            textcoords='offset points',
            ha='center', fontsize=7,
            color='#4CAF50' if sp >= 1 else '#F44336'
        )


plt.savefig("channels_comparison.png",
            dpi=150, bbox_inches='tight',
            facecolor='white')
print("\nPlot saved: channels_comparison.png")
plt.show()


# PRINT FINAL SUMMARY TABLE
print("\n" + "="*70)
print("FINAL SUMMARY")
print("="*70)

print(f"\n{'Model':<14} {'Layout':<6} "
      f"{'1st step':>10} {'Avg step':>10} "
      f"{'Recomp':>8} {'bs=1':>8} {'bs=32':>8}")
print("─" * 70)

for model_name in model_names:
    for layout in ["CF", "CL"]:
        key   = (model_name, layout)
        first, avg, recomp = train_results[key]
        t1    = infer_results[key].get(1, 0) or 0
        t32   = infer_results[key].get(32, 0) or 0
        print(f"{model_name:<14} {layout:<6} "
              f"{first:>10.1f} {avg:>10.3f} "
              f"{recomp:>8} {t1:>8.2f} {t32:>8.2f}")
    print("─" * 40)

print("\nConclusion:")
for model_name in model_names:
    cf_avg = train_results[(model_name, "CF")][1]
    cl_avg = train_results[(model_name, "CL")][1]
    sp     = cf_avg / cl_avg if cl_avg > 0 else 1

    cf_inf = infer_results[(model_name, "CF")].get(1, 1) or 1
    cl_inf = infer_results[(model_name, "CL")].get(1, 1) or 1
    sp_inf = cf_inf / cl_inf

    train_winner = "CL faster" if sp > 1.05 else \
                   "CF faster" if sp < 0.95 else "similar"
    infer_winner = "CL faster" if sp_inf > 1.05 else \
                   "CF faster" if sp_inf < 0.95 else "similar"

    print(f"  {model_name}: "
          f"training={train_winner} ({sp:.2f}x), "
          f"inference bs=1={infer_winner} ({sp_inf:.2f}x)")
