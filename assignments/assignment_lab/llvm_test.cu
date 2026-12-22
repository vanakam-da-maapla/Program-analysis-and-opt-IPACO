
#include <cuda_runtime.h>

// kernel_all_cases: all sync types, all structural combinations
__global__ void kernel_all_cases(int *data, int n, int flag)
{
    int tid = threadIdx.x + blockIdx.x * blockDim.x;

    // [1] not in loop, not in conditional
    __syncthreads();
}

__global__ void kernel_all_cases1(int *data, int n, int flag)
{
    int tid = threadIdx.x + blockIdx.x * blockDim.x;

    // [1] not in loop, not in conditional
    if(tid > 32)
    __syncthreads();

    for(int i=0; i<1; i++){
        __threadfence_block();
    }

    if(tid > 32)
    __threadfence();
}

__global__ void kernel_all_cases2(int *data, int n, int flag)
{
    int tid = threadIdx.x + blockIdx.x * blockDim.x;

    for(int i=0; i<1; i++){
        __threadfence_system();
    }

    __syncthreads();
}

__global__ void kernel_all_cases3(int *data, int n, int flag)
{
    int tid = threadIdx.x + blockIdx.x * blockDim.x;

    for(int i=0; i<1; i++){
        int a = tid;
    }
}

__global__ void kernel_all_cases4(int *data, int n, int flag)
{
    int tid = threadIdx.x + blockIdx.x * blockDim.x;

    if(tid > 32) return;

    __syncthreads();
}