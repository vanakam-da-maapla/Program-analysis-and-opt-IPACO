#include <cmath>
#include <cuda.h>
#include <cuda_runtime.h>
#include <stdio.h>
#include <math.h>

using namespace std;


__global__ void kernelDistance(int *q, int *P, int r, int D, int *count, int N){

    int gtid = blockIdx.x * blockDim.x + threadIdx.x;

    if(gtid >= N) return;
    double pointSub = 0; 
    for(int i=0; i<D; i++){
        //  printf("\ngid: %d, P[gtid + i]: %d, q: %d", gtid, P[gtid * D + i], q[i]);
        double sub = P[gtid * D + i] - q[i];
        // printf("\ngid: %d, P[gtid + i]: %d, q: %d, sub: %f", gtid, P[gtid * D + i], q[i], sub*sub);
        pointSub += sub * sub;
        // printf("\ngid: %d, P[gtid + i]: %d, q: %d, sub: %f, pointSub: %f", gtid, P[gtid * D + i], q[i], sub*sub, pointSub);
    }

    // printf("pointSub: %f", pointSub);
    pointSub = sqrt(pointSub);
    int result = pointSub <= r ? 1 : 0;

    //  printf("pointSub: %f, %d", pointSub, *count);
    atomicAdd(count, result);
    // printf("pointSub: %f, %d", pointSub, *count);
}

__global__ void kernel2(int *result, int *count, int len){

}

int main(){


    //
    int N=5, D=2, r;
    int *q, *P, *count;

    //
    int *d_q, *d_P, *d_count;

    // q = (int *) malloc(D * sizeof(int));
    // P = (int *) malloc(D * N * sizeof(int));

    //load values from inp.txt ********************************************************************************
    
     FILE *f = fopen("inp.txt", "r");
        if (!f) { perror("open"); return 1; }

        // int throwaway, n = 0;
        // if (fscanf(f, "%d", &throwaway) != 1) { fprintf(stderr, "no first int\n"); return 1; }

        fscanf(f, "%d", &N);
        fscanf(f, "%d", &D);

        q = (int *) malloc(D * sizeof(int));
        P = (int *) malloc(D * N * sizeof(int));

        for(int i=0; i<D; i++){
            fscanf(f, "%d", &q[i]);
        }

        fscanf(f, "%d", &r);

        for(int i=0; i<N; i++){
            for(int j=0; j<D; j++){
                fscanf(f, "%d", &P[i * D + j]);
            }
        }

        // printf("\n%d, %d, %d\n", N, D, r);
        // for(int i=0; i<D; i++){
        //     printf("q: %d", q[i]);
        // }

        // for(int i=0; i<N; i++){
        //     for(int j=0; j<D; j++){
        //         printf("\nP: %d", P[i * D + j]);
        //     }
        // }
        // int z[100];
        // while (n < 100 && fscanf(f, "%d", &z[n]) == 1) {
        //     n++;
        // }

        /* compute big/small/avg over z[0..n-1] and print avg with %.2f */
        fclose(f);
    //load values from inp.txt ********************************************************************************
    count = (int *) malloc(sizeof(int));
    *count = 0;

    // printf("\n%d, %d, %d\n", N, D, r);
    
    //  for(int i=0; i<D; i++){
    //     printf("q: %d", q[i]);
    // }

    // for(int i=0; i<N; i++){
    //     for(int j=0; j<D; j++){
    //         printf("\nP: %d", P[i * D + j]);
    //     }
    // }

    //
    cudaMalloc(&d_q, D * sizeof(int));
    cudaMalloc(&d_P, D * N * sizeof(int));
    cudaMalloc(&d_count, N * sizeof(int));

    //
    cudaMemcpy(d_q, q, D * sizeof(int), cudaMemcpyHostToDevice);
    cudaMemcpy(d_P, P, D * N * sizeof(int), cudaMemcpyHostToDevice);
    cudaMemcpy(d_count, count, sizeof(int), cudaMemcpyHostToDevice);

    //
    int numOfThreads = 256;
    int gridSize = ceil(N * 1.0 / numOfThreads);
    // if(D % numOfThreads != 0){
    //     gridSize += 1;
    // }

    kernelDistance<<<gridSize, numOfThreads>>>(d_q, d_P, r, D, d_count, N);

    //
    cudaMemcpy(count, d_count, sizeof(int), cudaMemcpyDeviceToHost);

    // int count=0;
    // for(int i=0; i<N; i++){
    //     if(result[i] == 1) count++;
    // }

    printf("\nCount: %d", *count);


    // scanf("%d %d", &N, &D);
    

    // printf("n, D %d, %d", N, D);

    return 0;
}