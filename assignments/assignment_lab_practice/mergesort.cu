#include <iostream>
#include <vector>
#include <cstdlib>
#include <cuda_runtime.h>
#include <device_launch_parameters.h>



__global__ void merge_sort_kernel(int* d_in, int* d_out, int width, int n) {
    // Each thread handles the merging of two sub-arrays
    int tid = blockIdx.x * blockDim.x + threadIdx.x;
    
    // Calculate the starting index of the left sub-array for this thread
    int start = tid * 2 * width;

    // If the start index is beyond the array bounds, do nothing
    if (start >= n) return;

    // Calculate mid and end boundaries, ensuring we don't go out of bounds
    int mid = min(start + width, n);
    int end = min(start + 2 * width, n);

    int i = start;   // Pointer for left sub-array
    int j = mid;     // Pointer for right sub-array
    int k = start;   // Pointer for the output array

    // Standard merge logic
    while (i < mid && j < end) {
        if (d_in[i] <= d_in[j]) {
            d_out[k++] = d_in[i++];
        } else {
            d_out[k++] = d_in[j++];
        }
    }

    // Copy any remaining elements from the left sub-array
    while (i < mid) {
        d_out[k++] = d_in[i++];
    }

    // Copy any remaining elements from the right sub-array
    while (j < end) {
        d_out[k++] = d_in[j++];
    }
}



int main() {
    int n = 1 << 20; // Example: Sort 1 million elements (1,048,576)
    size_t size = n * sizeof(int);

    // 1. Allocate and initialize host memory
    std::vector<int> h_data(n);
    for (int i = 0; i < n; i++) {
        h_data[i] = n-i;
    }

    // 2. Allocate device memory (Need two buffers for Ping-Pong merging)
    int *d_A, *d_B;
    cudaMalloc(&d_A, size);
    cudaMalloc(&d_B, size);

    // 3. Copy data to device
    cudaMemcpy(d_A, h_data.data(), size, cudaMemcpyHostToDevice);

    // 4. Setup pointers for Ping-Pong buffers
    int* d_in = d_A;
    int* d_out = d_B;

    // 5. Iterative Bottom-Up Merge Sort
    int threadsPerBlock = 256;
    
    for (int width = 1; width < n; width *= 2) {
        // Calculate how many merge operations are needed at this width
        int num_merges = (n + (2 * width) - 1) / (2 * width);
        int blocksPerGrid = (num_merges + threadsPerBlock - 1) / threadsPerBlock;

        // Launch kernel
        merge_sort_kernel<<<blocksPerGrid, threadsPerBlock>>>(d_in, d_out, width, n);
        cudaDeviceSynchronize(); // Ensure pass is complete before the next width

        // Swap the input and output pointers for the next iteration
        int* temp = d_in;
        d_in = d_out;
        d_out = temp;
    }

    // 6. Copy the sorted data back to the host
    // Because we swap at the end of the loop, d_in always points to the fully sorted array
    cudaMemcpy(h_data.data(), d_in, size, cudaMemcpyDeviceToHost);

    // 7. Verify the sort (Optional)
    bool is_sorted = true;
    for (int i = 0; i < n - 1; i++) {
        if (h_data[i] > h_data[i + 1]) {
            is_sorted = false;
            std::cout << "Sort failed at index " << i << "\n";
            break;
        }
    }
    
    if (is_sorted) {
        std::cout << "Array sorted successfully!\n";
    }

    // 8. Free device memory
    cudaFree(d_A);
    cudaFree(d_B);

    return 0;
}