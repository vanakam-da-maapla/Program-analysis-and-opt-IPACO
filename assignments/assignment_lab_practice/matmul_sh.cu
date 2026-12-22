#include <iostream>
#include <cuda.h>
#include <cuda_runtime.h>



__global__ void matmul_sh1(float *A, float *B, float *C, int m, int n, int tile_width){

    //
    extern __shared__ float sharedMem[];
    int tile_size = tile_width * tile_width;

    //
    float *sh_A = sharedMem;
    float *sh_B = &sharedMem[tile_size];
    float *sh_C = &sharedMem[2*tile_size];

    //
    int gtidx = (blockIdx.x * blockDim.x) + threadIdx.x;
    int gtidy = (blockIdx.y * blockDim.y) + threadIdx.y;
    int tidx = threadIdx.x;
    int tidy = threadIdx.y;

    //
    int gridLeny = gridDim.y * blockDim.y;
    int gridLenx = gridDim.x * blockDim.x;
    int numOfGridy = n/(gridLeny);
    int numOfGridx = n/(gridLenx);

    //
    for(int gridIdy=0; gridIdy < numOfGridy; gridIdy++){    
        for(int gridIdx=0; gridIdx < numOfGridx; gridIdx++){

            int startIndex_y = gridIdy * gridLeny;
            int startIndex_x = gridIdx * gridLenx;
            
            float sum=0;
            for(int tileIndex=0; tileIndex < n; tileIndex += tile_width){
                
                //
                // if(gtidy < m && gtidx < n){
                    sh_A[tidy * tile_width + tidx] = A[(startIndex_y + gtidy) * n + (tileIndex * tile_width + tidx)];
                    sh_B[tidy * tile_width + tidx] = B[(tileIndex * tile_width + tidy) * n + (startIndex_x + gtidx)];
                    // sh_C[tidy * tile_width + tidx] = 0;
                // }

                __syncthreads();

                // float sum=0;
                for(int k=0; k < tile_width; k++){
                    sum += sh_A[tidy * tile_width + k] * sh_B[k * n + tidx];
                }

                // sh_C[tidy * tile_width + tidx] += sum;
                __syncthreads();
            }

            C[(startIndex_y + gtidy) * n + (startIndex_x + gtidx)] += sum; //sh_C[tidy * tile_width + tidx];
        }
    }


}

__global__ void matmul_sh(float *A, float *B, float *C, int m, int n, int tile_width){
    // Partition shared memory
    extern __shared__ float sharedMem[];
    int tile_size = tile_width * tile_width;

    float *sh_A = sharedMem;
    float *sh_B = &sharedMem[tile_size];
    // sh_C is allocated but we can use the 'sum' register for better performance
    // float *sh_C = &sharedMem[2*tile_size]; 

    int gtidx = (blockIdx.x * blockDim.x) + threadIdx.x;
    int gtidy = (blockIdx.y * blockDim.y) + threadIdx.y;
    int tidx = threadIdx.x;
    int tidy = threadIdx.y;

    int gridLeny = gridDim.y * blockDim.y;
    int gridLenx = gridDim.x * blockDim.x;
    int numOfGridy = m / (gridLeny); 
    int numOfGridx = n / (gridLenx);

    // Grid-stride loops to cover the matrix if it's larger than the grid
    for(int gridIdy=0; gridIdy < numOfGridy; gridIdy++){    
        for(int gridIdx=0; gridIdx < numOfGridx; gridIdx++){

            int startIndex_y = gridIdy * gridLeny;
            int startIndex_x = gridIdx * gridLenx;
            
            float sum = 0;
            // Loop over tiles to compute the dot product
            for(int tileIndex=0; tileIndex < n; tileIndex += tile_width){
                
                // Load tiles into shared memory
                // 1. Fixed indexing: removed '* tile_width' from tileIndex inside global access
                if ((startIndex_y + gtidy) < m && (tileIndex + tidx) < n)
                    sh_A[tidy * tile_width + tidx] = A[(startIndex_y + gtidy) * n + (tileIndex + tidx)];
                else
                    sh_A[tidy * tile_width + tidx] = 0;

                if ((tileIndex + tidy) < n && (startIndex_x + gtidx) < n)
                    sh_B[tidy * tile_width + tidx] = B[(tileIndex + tidy) * n + (startIndex_x + gtidx)];
                else
                    sh_B[tidy * tile_width + tidx] = 0;

                __syncthreads();

                // Compute partial sum for this tile
                for(int k=0; k < tile_width; k++){
                    // 2. Fixed indexing: stride for sh_B is tile_width, not n
                    sum += sh_A[tidy * tile_width + k] * sh_B[k * tile_width + tidx];
                }

                __syncthreads();
            }

            // Store result to global memory
            if ((startIndex_y + gtidy) < m && (startIndex_x + gtidx) < n) {
                // Using '=' instead of '+=' because d_C was not initialized to zero in main
                C[(startIndex_y + gtidy) * n + (startIndex_x + gtidx)] = sum;
            }
        }
    }
}

int main(){

    int m= 1 << 10;
    int n= 1 << 10;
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
    int tile_width = 8;
    dim3 blockDim(tile_width, tile_width);
    dim3 gridDim(2, 2);

    //
    matmul_sh<<<gridDim, blockDim, (3 * tile_width * tile_width * sizeof(float))>>>(d_A, d_B, d_C, m, n, tile_width);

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