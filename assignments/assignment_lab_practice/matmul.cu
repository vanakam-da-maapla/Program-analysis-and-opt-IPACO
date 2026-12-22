#include <iostream>
#include <cuda.h>
#include <cuda_runtime.h>




__global__ void matmul_kernel(float *A, float *B, float *C, int m, int n){

    int row_num = (blockIdx.y * blockDim.y) + threadIdx.y;
    int col_num = (blockIdx.x * blockDim.x) + threadIdx.x;

    float sum=0;
    for(int k=0; k<m; k++){

        sum += A[(row_num * n) + k] * B[(k*n) + col_num];
    }
    C[(row_num * n) + col_num] = sum;
}


int main(){

    int m=32;
    int n=32;
    int mat_size = m*n*sizeof(float);

    //
    float *A = (float*) malloc(mat_size);
    float *B = (float*) malloc(mat_size);
    float *C = (float*) malloc(mat_size);

    //
    float *d_A, *d_B, *d_C;

    //
    for(int i=0; i<m; i++){
        for(int j=0; j<n; j++){
            A[i*n+j] = 2.0;
            B[i*n+j] = 2.0;

        }
    }

    //
    cudaMalloc(&d_A, mat_size);
    cudaMalloc(&d_B, mat_size);
    cudaMalloc(&d_C, mat_size);

    //
    cudaMemcpy(d_A, A, mat_size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_B, B, mat_size, cudaMemcpyHostToDevice);

    //
    dim3 blockDim(m, n);
    dim3 gridDim(1, 1);

    //
    matmul_kernel<<<gridDim, blockDim>>>(d_A, d_B, d_C, m, n);

    //
    cudaMemcpy(C, d_C, mat_size, cudaMemcpyDeviceToHost);

    //
    for(int i=0; i<m; i++){
         printf("\n");
        for(int j=0; j<n; j++){
            printf("%f ", C[i*n+j]);

        }
    }


    //
    cudaFree(d_A);
    cudaFree(d_B);
    cudaFree(d_C);

    //
    free(A);
    free(B);
    free(C);
 

    return 0;
}