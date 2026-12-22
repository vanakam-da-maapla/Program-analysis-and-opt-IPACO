#include <iostream>
#include <cuda_runtime.h>


/*
 ../../build/bin/clang++ -S -g -emit-llvm main_2.cu

*/


// CUDA Kernel to add two vectors: C = A + B
// no cuda_runtime.h needed
__global__ void vectorAdd(const float *A, const float *B, float *C, int numElements) {
    // for (int i = 0; i < numElements; ++i) {
        C[threadIdx.x] = A[threadIdx.x] + B[threadIdx.x];
    // }

    printf("tid: %d\n", threadIdx.x);
}

int main() {
    int numElements = 256;
    size_t size = numElements * sizeof(float);

    // Host vectors
    float *h_A = (float *)malloc(size);
    float *h_B = (float *)malloc(size);
    float *h_C = (float *)malloc(size);

    // Initialize host vectors
    for (int i = 0; i < numElements; ++i) {
        h_A[i] = 1.0f;
        h_B[i] = 2.0f;
    }

    // Device vectors
    float *d_A, *d_B, *d_C;
    cudaMalloc((void **)&d_A, size);
    cudaMalloc((void **)&d_B, size);
    cudaMalloc((void **)&d_C, size);

    // Copy data from host to device
    cudaMemcpy(d_A, h_A, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_B, h_B, size, cudaMemcpyHostToDevice);

    // Launch the Vector Add CUDA Kernel
    int threadsPerBlock = 256;
    int blocksPerGrid = (numElements + threadsPerBlock - 1) / threadsPerBlock;
    vectorAdd<<<1, numElements>>>(d_A, d_B, d_C, numElements);

    // Copy result back to host
    cudaMemcpy(h_C, d_C, size, cudaMemcpyDeviceToHost);

    // Verify result
    if (h_C[0] == 3.0f) {
        std::cout << "Success!" << std::endl;
    }

    // Free memory
    cudaFree(d_A); cudaFree(d_B); cudaFree(d_C);
    free(h_A); free(h_B); free(h_C);

    return 0;
}