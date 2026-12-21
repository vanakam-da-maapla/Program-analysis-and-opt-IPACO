import time
import os
import shutil
import random
import torch
import torch.nn as nn
from torch.utils.data import DataLoader, Subset, Dataset, Sampler

# Real Domain Libraries
import torchvision
import torchvision.transforms as T
from torchvision.models import resnet50, densenet121, mobilenet_v3_large

import torchaudio

from datasets import load_dataset
from transformers import AutoTokenizer, AutoModelForSequenceClassification

import torch._dynamo
from smart_compile import smart_compile, _COMPILATION_CACHE

# ==========================================
# 0. LOGGING UTILITY
# ==========================================
LOG_FILE = "benchmark_results.txt"

def log_and_print(text):
    print(text)
    with open(LOG_FILE, "a", encoding="utf-8") as f:
        f.write(text + "\n")

if os.path.exists(LOG_FILE):
    os.remove(LOG_FILE)

# ==========================================
# 1. CACHE CLEARING
# ==========================================
def clear_all_caches():
    """Wipes all memory, disk, and custom caches aggressively."""
    torch.compiler.reset()
    torch._dynamo.utils.counters.clear()
    _COMPILATION_CACHE.clear()
    
    cache_dirs = [
        os.environ.get("TORCHINDUCTOR_CACHE_DIR"),
        os.path.expanduser("~/.cache/torch/inductor"),
        f"/tmp/torchinductor_{os.environ.get('USER', 'root')}"
    ]
    for d in cache_dirs:
        if d and os.path.exists(d):
            try: shutil.rmtree(d, ignore_errors=True)
            except: pass
            
    if torch.cuda.is_available():
        torch.cuda.empty_cache()

# ==========================================
# 2. DYNAMIC BATCH SAMPLER
# ==========================================
class DynamicBatchSampler(Sampler):
    """
    Yields batches of varying sizes (e.g., alternating between full size and half size).
    This intentionally triggers Dynamo graph recompilations due to changing batch dimensions.
    """
    def __init__(self, dataset, base_batch_size=16):
        self.dataset = dataset
        self.base_batch_size = base_batch_size
        
    def __iter__(self):
        indices = list(range(len(self.dataset)))
        random.shuffle(indices)
        batch = []
        for idx in indices:
            batch.append(idx)
            target_size = random.choice([self.base_batch_size, max(1, self.base_batch_size // 2)])
            
            if len(batch) >= target_size:
                yield batch
                batch = []
        if len(batch) > 0:
            yield batch
            
    def __len__(self):
        return len(self.dataset) // self.base_batch_size

# ==========================================
# 3. VISION FACTORY 
# ==========================================
class DynamicResize:
    def __call__(self, img):
        size = torch.randint(128, 224, (1,)).item()
        return T.functional.resize(img, [size, size], antialias=True)

def vision_collate(batch):
    # Resizes all images in the batch to match the dynamically generated size of the first image
    target_size = batch[0][0].shape[1:] 
    xs = [T.functional.resize(item[0], target_size, antialias=True) for item in batch]
    ys = torch.tensor([item[1] for item in batch])
    return torch.stack(xs), ys

def get_vision_setup(model_class, dataset_class, num_classes, dynamic_shapes=True):
    print(f"Downloading/Loading Vision Dataset (Dynamic Shapes: {dynamic_shapes})...")
    
    if dynamic_shapes:
        transform = T.Compose([
            T.ToTensor(),
            DynamicResize()
        ])
        collate = vision_collate
    else:
        # Standard fixed-shape preprocessing
        transform = T.Compose([
            T.Resize((224, 224), antialias=True),
            T.ToTensor()
        ])
        collate = None # Let DataLoader use standard default_collate
        
    full_ds = dataset_class(root='./data', train=True, download=True, transform=transform)
    dataset = Subset(full_ds, range(128))
    model = model_class(num_classes=num_classes)
    
    return model, dataset, collate, "vision"


# ==========================================
# 4. NLP FACTORY 
# ==========================================
try:
    print("Pre-fetching HuggingFace Datasets...")
    _ag_news = load_dataset("ag_news", split="train[:128]")
    _imdb = load_dataset("imdb", split="train[:128]")
except Exception as e:
    print(f"Warning: Failed to load HF datasets. {e}")
    _ag_news, _imdb = None, None

class GenericNLPDataset(Dataset):
    def __init__(self, hf_ds):
        self.hf_ds = hf_ds
    def __len__(self): 
        return len(self.hf_ds) if self.hf_ds else 0
    def __getitem__(self, idx):
        return self.hf_ds[idx]['text'], self.hf_ds[idx]['label']

def get_nlp_setup(model_id, num_labels, global_ds, max_length=512):
    print(f"Downloading/Loading {model_id}...")
    tokenizer = AutoTokenizer.from_pretrained(model_id)
    
    if tokenizer.pad_token is None:
        tokenizer.pad_token = tokenizer.eos_token
        
    model = AutoModelForSequenceClassification.from_pretrained(model_id, num_labels=num_labels)
    if model.config.pad_token_id is None:
        model.config.pad_token_id = tokenizer.pad_token_id
        
    dataset = GenericNLPDataset(global_ds)

    def nlp_collate(batch):
        # Tokenizes dynamically based on the longest sequence in the current batch
        texts = [item[0] for item in batch]
        labels = torch.tensor([item[1] for item in batch])
        encodings = tokenizer(texts, padding=True, truncation=True, max_length=max_length, return_tensors="pt")
        return encodings['input_ids'], labels

    return model, dataset, nlp_collate, "nlp"

# ==========================================
# 5. AUDIO FACTORY
# ==========================================
class AudioCNN(nn.Module):
    def __init__(self):
        super().__init__()
        self.conv = nn.Sequential(
            nn.Conv1d(1, 16, kernel_size=8, stride=4), nn.ReLU(),
            nn.AdaptiveAvgPool1d(1),
            nn.Flatten(),
            nn.Linear(16, 2)
        )
    def forward(self, x): 
        return self.conv(x)

def audio_collate(batch):
    # RNN pad sequence pads to the max length within the specific batch
    waveforms = [item[0].squeeze(0) for item in batch]
    labels = torch.tensor([1 if item[2][0] == 1 else 0 for item in batch]) 
    padded_waves = torch.nn.utils.rnn.pad_sequence(waveforms, batch_first=True)
    return padded_waves.unsqueeze(1), labels 

def get_audio_setup():
    print("Downloading/Loading YesNo Audio Dataset...")
    full_ds = torchaudio.datasets.YESNO(root='./data', download=True)
    dataset = Subset(full_ds, range(60))
    model = AudioCNN()
    return model, dataset, audio_collate, "audio"


def getDataLoader(domain_name, model_class_or_instance, dataset, collate_fn, domain_type, num_epochs=1, batch_size=16, use_batch_sampler=False):

    if use_batch_sampler:
        sampler = DynamicBatchSampler(dataset, base_batch_size=batch_size)
        loader = DataLoader(dataset, batch_sampler=sampler, collate_fn=collate_fn)
        print(f"[{domain_name}] Using Dynamic Batch Sampler + Custom Collate.")
    else:
        loader = DataLoader(dataset, batch_size=batch_size, drop_last=False, collate_fn=collate_fn)
        print(f"[{domain_name}] Using Standard Batching + Custom Collate.")
    
    return loader;

# ==========================================
# 6. BENCHMARK ENGINE
# ==========================================
def run_benchmark(domain_name, model_class_or_instance, dataset, collate_fn, domain_type, num_epochs=1, batch_size=16, use_batch_sampler=False):
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    
    loader = getDataLoader(domain_name, model_class_or_instance, dataset, collate_fn, domain_type, num_epochs, batch_size, use_batch_sampler)
    results = {}
    sample_input_shape = None
    
    for strategy in ["Standard torch.compile", "Smart Compile"]:
    # for strategy in ["Smart Compile"]:
        clear_all_caches()
        
        model = model_class_or_instance.to(device)
        criterion = nn.CrossEntropyLoss()
        optimizer = torch.optim.Adam(model.parameters(), lr=0.0001)
        
        analysis_time = 0.0
        
        if strategy == "Smart Compile":
            t0 = time.time()
            compiled_model = smart_compile(model, verbose=False)
            analysis_time = time.time() - t0
        else:
            compiled_model = torch.compile(model)
            
        if device.type == "cuda": torch.cuda.synchronize()
        
        # ---------------------------------------------------------
        # TIMED EXECUTION PHASE
        # ---------------------------------------------------------
        exec_start = time.time()
        epoch_iter = iter(loader)
        
        try:
            first_x, first_y = next(epoch_iter)
        except StopIteration:
            continue

        if sample_input_shape is None:
            sample_input_shape = tuple(first_x.shape)
            
        first_y = first_y.to(device)
        optimizer.zero_grad()
        
        if domain_type == "nlp":
            first_x = first_x.to(device)
            first_out = compiled_model(first_x).logits
        else:
            first_x = first_x.to(device)
            first_out = compiled_model(first_x)
            
        first_loss = criterion(first_out, first_y)
        first_loss.backward()
        optimizer.step()
        
        if device.type == "cuda": torch.cuda.synchronize()
        
        # Record baseline initial compile count
        initial_compiles = torch._dynamo.utils.counters["frames"].get("total", 0)
        
        # Continue Epoch 0 (First Epoch)
        for x, y in epoch_iter:
            y = y.to(device)
            optimizer.zero_grad()
            
            x = x.to(device)
            out = compiled_model(x).logits if domain_type == "nlp" else compiled_model(x)
                
            loss = criterion(out, y)
            loss.backward()
            optimizer.step()
            
        # --- NEW: Capture End of Epoch 1 ---
        if device.type == "cuda": torch.cuda.synchronize()
        epoch_1_end = time.time()
        epoch_1_time = epoch_1_end - exec_start
        epoch_1_recompiles = torch._dynamo.utils.counters["frames"].get("total", 0) - initial_compiles
            
        # Subsequent Epochs (Epoch 2 onwards)
        for epoch in range(1, num_epochs):
            for x, y in loader:
                y = y.to(device)
                optimizer.zero_grad()
                
                x = x.to(device)
                out = compiled_model(x).logits if domain_type == "nlp" else compiled_model(x)
                    
                loss = criterion(out, y)
                loss.backward()
                optimizer.step()
                
        # --- Capture Total End ---
        if device.type == "cuda": torch.cuda.synchronize()
        exec_end = time.time()
        
        total_compiles = torch._dynamo.utils.counters["frames"].get("total", 0)
        total_recompiles = total_compiles - initial_compiles
        total_time = exec_end - exec_start
        
        results[strategy] = {
            "Analysis Time": analysis_time,
            "Epoch 1 Exec Time": epoch_1_time,
            "Total Exec Time": total_time,
            "Total Time": analysis_time + total_time,
            "Initial Compiles": initial_compiles,
            "Epoch 1 Recompiles": epoch_1_recompiles,
            "Total Recompiles": total_recompiles
        }
        
    # Write to console and file
    log_and_print(f"\n--- Domain: {domain_name} ({num_epochs} Epochs) ---")
    log_and_print(f"Sample Input Shape (Batch): {sample_input_shape}") 
    log_and_print(f"{'Metric':<25} | {'Standard torch.compile':<25} | {'Smart Compile'}")
    log_and_print("-" * 80)
    log_and_print(f"{'Analysis Time (AST)':<25} | {'N/A':<25} | {results['Smart Compile']['Analysis Time']:.4f}s")
    log_and_print(f"{'Epoch 1 Exec Time':<25} | {results['Standard torch.compile']['Epoch 1 Exec Time']:.4f}s{' ' * 18}| {results['Smart Compile']['Epoch 1 Exec Time']:.4f}s")
    log_and_print(f"{'Total Exec Time (All)':<25} | {results['Standard torch.compile']['Total Exec Time']:.4f}s{' ' * 18}| {results['Smart Compile']['Total Exec Time']:.4f}s")
    log_and_print(f"{'Total End-to-End Time':<25} | {results['Standard torch.compile']['Total Time']:.4f}s{' ' * 18}| {results['Smart Compile']['Total Time']:.4f}s")
    log_and_print("-" * 80)
    log_and_print(f"{'Initial Compiles (Setup)':<25} | {results['Standard torch.compile']['Initial Compiles']:<25} | {results['Smart Compile']['Initial Compiles']}")
    log_and_print(f"{'Epoch 1 Recompiles':<25} | {results['Standard torch.compile']['Epoch 1 Recompiles']:<25} | {results['Smart Compile']['Epoch 1 Recompiles']}")
    log_and_print(f"{'Total Recompiles':<25} | {results['Standard torch.compile']['Total Recompiles']:<25} | {results['Smart Compile']['Total Recompiles']}")


if __name__ == "__main__":
    torch.set_float32_matmul_precision('high')
    log_and_print("Starting Production Multi-Domain Benchmark (Heavyweight Edition)")
    
    EPOCHS = 1
    USE_DYNAMIC_SAMPLER = True  # Try setting this to False if you want to isolate standard recompilations
    
    # ----------------------------------------
    # VISION MODELS
    # ----------------------------------------
    v1_m, v1_ds, v1_c, v1_t = get_vision_setup(resnet50, torchvision.datasets.CIFAR100, num_classes=100)
    run_benchmark("Vision (CIFAR-100 + ResNet50)", v1_m, v1_ds, v1_c, v1_t, EPOCHS, batch_size=17, use_batch_sampler=USE_DYNAMIC_SAMPLER)
    
    v2_m, v2_ds, v2_c, v2_t = get_vision_setup(densenet121, torchvision.datasets.CIFAR100, num_classes=100)
    run_benchmark("Vision (CIFAR-100 + DenseNet121)", v2_m, v2_ds, v2_c, v2_t, EPOCHS, batch_size=16, use_batch_sampler=USE_DYNAMIC_SAMPLER)

    v3_m, v3_ds, v3_c, v3_t = get_vision_setup(mobilenet_v3_large, torchvision.datasets.CIFAR10, num_classes=10)
    run_benchmark("Vision (CIFAR-10 + MobileNetV3)", v3_m, v3_ds, v3_c, v3_t, EPOCHS, batch_size=16)

    
    # ----------------------------------------
    # NLP MODELS
    # ----------------------------------------
    n1_m, n1_ds, n1_c, n1_t = get_nlp_setup("gpt2", num_labels=4, global_ds=_ag_news, max_length=512)
    run_benchmark("NLP (AG_News + GPT-2)", n1_m, n1_ds, n1_c, n1_t, EPOCHS, batch_size=8, use_batch_sampler=USE_DYNAMIC_SAMPLER)
    
    n2_m, n2_ds, n2_c, n2_t = get_nlp_setup("allenai/longformer-base-4096", num_labels=2, global_ds=_imdb, max_length=1024)
    run_benchmark("NLP (IMDB + Longformer)", n2_m, n2_ds, n2_c, n2_t, EPOCHS, batch_size=2, use_batch_sampler=USE_DYNAMIC_SAMPLER)
    
    # ----------------------------------------
    # AUDIO
    # ----------------------------------------
    a_model, a_ds, a_collate, a_type = get_audio_setup()
    run_benchmark("Audio (YesNo + CNN)", a_model, a_ds, a_collate, a_type, EPOCHS, batch_size=16, use_batch_sampler=USE_DYNAMIC_SAMPLER)