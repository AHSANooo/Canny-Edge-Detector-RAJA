#include "gaussian.hpp"
#include <cmath>
#if defined(RAJA_ENABLE_CUDA)
#include <cuda_runtime.h>
#endif
#define VERBOSE 0
#define BOOSTBLURFACTOR 90.0

#if defined(RAJA_ENABLE_CUDA)
namespace {
constexpr int kGaussMaxKernel = 64;
constexpr int kGaussBlockX = 16;
constexpr int kGaussBlockY = 16;
__constant__ float c_gauss_kernel[kGaussMaxKernel];

__global__ void gaussian_blur_x_kernel(const unsigned char* image, float* tempim,
                                       int rows, int cols, int radius)
{
   extern __shared__ float shared_row[];
   const int r = blockIdx.y * blockDim.y + threadIdx.y;
   const int c = blockIdx.x * blockDim.x + threadIdx.x;
   const int shared_stride = blockDim.x + 2 * radius;
   const int shared_base = threadIdx.y * shared_stride;
   const int shared_c = threadIdx.x + radius;

   if(r < rows){
      const int center_idx = r * cols + c;
      shared_row[shared_base + shared_c] = (c < cols) ? static_cast<float>(image[center_idx]) : 0.0f;

      for(int offset = threadIdx.x; offset < radius; offset += blockDim.x){
         const int left_c = c - radius + offset;
         const int right_c = c + blockDim.x + offset;
         shared_row[shared_base + offset] = (left_c >= 0 && left_c < cols)
            ? static_cast<float>(image[r * cols + left_c]) : 0.0f;
         shared_row[shared_base + shared_c + blockDim.x + offset] = (right_c >= 0 && right_c < cols)
            ? static_cast<float>(image[r * cols + right_c]) : 0.0f;
      }
   }

   __syncthreads();

   if(r < rows && c < cols){
      float dot = 0.0f;
      float sum = 0.0f;
      for(int cc = -radius; cc <= radius; ++cc){
         const int src_col = c + cc;
         if(src_col >= 0 && src_col < cols){
            const float w = c_gauss_kernel[radius + cc];
            dot += shared_row[shared_base + shared_c + cc] * w;
            sum += w;
         }
      }
      tempim[r * cols + c] = dot / sum;
   }
}

__global__ void gaussian_blur_y_kernel(const float* tempim, short int* smoothedim,
                                       int rows, int cols, int radius)
{
   extern __shared__ float shared_col[];
   const int r = blockIdx.y * blockDim.y + threadIdx.y;
   const int c = blockIdx.x * blockDim.x + threadIdx.x;
   const int shared_stride = blockDim.y + 2 * radius;
   const int shared_base = threadIdx.x * shared_stride;
   const int shared_r = threadIdx.y + radius;

   if(c < cols){
      const int center_idx = r * cols + c;
      shared_col[shared_base + shared_r] = (r < rows) ? tempim[center_idx] : 0.0f;

      for(int offset = threadIdx.y; offset < radius; offset += blockDim.y){
         const int up_r = r - radius + offset;
         const int down_r = r + blockDim.y + offset;
         shared_col[shared_base + offset] = (up_r >= 0 && up_r < rows) ? tempim[up_r * cols + c] : 0.0f;
         shared_col[shared_base + shared_r + blockDim.y + offset] = (down_r >= 0 && down_r < rows)
            ? tempim[down_r * cols + c] : 0.0f;
      }
   }

   __syncthreads();

   if(r < rows && c < cols){
      float dot = 0.0f;
      float sum = 0.0f;
      for(int rr = -radius; rr <= radius; ++rr){
         const int src_row = r + rr;
         if(src_row >= 0 && src_row < rows){
            const float w = c_gauss_kernel[radius + rr];
            dot += shared_col[shared_base + shared_r + rr] * w;
            sum += w;
         }
      }
      smoothedim[r * cols + c] = static_cast<short int>(dot * BOOSTBLURFACTOR / sum + 0.5f);
   }
}

inline bool upload_gaussian_kernel(const float* kernel, int windowsize)
{
   if(windowsize > kGaussMaxKernel) return false;
   const size_t bytes = static_cast<size_t>(windowsize) * sizeof(float);
   return cudaMemcpyToSymbol(c_gauss_kernel, kernel, bytes) == cudaSuccess;
}
} // namespace
#endif

/*******************************************************************************
* PROCEDURE: gaussian_smooth
* PURPOSE: Blur an image with a gaussian filter.
* NAME: Mike Heath
* DATE: 2/15/96
*******************************************************************************/
void gaussian_smooth(const chai::ManagedArray<unsigned char>& image, int rows, int cols, float sigma,
        chai::ManagedArray<short int>& smoothedim)
{
    printf("\n==================== Gaussian_Smooth ===================\n");
    clock_t ini_gaussian_smooth = clock();
   int windowsize,        /* Dimension of the gaussian kernel. */
      center;            /* Half of the windowsize. */
   chai::ManagedArray<float> tempim,        /* Buffer for separable filter gaussian smoothing. */
         kernel;        /* A one dimensional gaussian kernel. */

   const int pixels = rows * cols;
   if(rows <= 0 || cols <= 0 || sigma <= 0.0f){
      smoothedim = canny_port::make_work_array<short int>(0);
      fprintf(stderr, "Invalid image dimensions or sigma in gaussian_smooth().\n");
      return;
   }

   /****************************************************************************
   * Create a 1-dimensional gaussian smoothing kernel.
   ****************************************************************************/
   if(VERBOSE) printf("   Computing the gaussian smoothing kernel.\n");
   make_gaussian_kernel(sigma, kernel, &windowsize);
   center = windowsize / 2;

   /****************************************************************************
   * Allocate a temporary buffer image and the smoothed image.
   ****************************************************************************/
   tempim = canny_port::make_work_array<float>(pixels);
   smoothedim = canny_port::make_work_array<short int>(pixels);

   /****************************************************************************
   * Blur in the x - direction.
   ****************************************************************************/
   clock_t ini_blur_x = clock();
   if(VERBOSE) printf("   Bluring the image in the X-direction.\n");
#if defined(RAJA_ENABLE_CUDA)
   bool used_cuda = false;
   if(upload_gaussian_kernel(kernel.data(chai::ExecutionSpace::CPU), windowsize)){
      const unsigned char* d_image = image.data(chai::ExecutionSpace::GPU);
      float* d_temp = tempim.data(chai::ExecutionSpace::GPU);

      dim3 block(kGaussBlockX, kGaussBlockY);
      dim3 grid((cols + block.x - 1) / block.x, (rows + block.y - 1) / block.y);
      const int radius = center;
      const size_t shared_bytes = static_cast<size_t>(block.y) * (block.x + 2 * radius) * sizeof(float);
      gaussian_blur_x_kernel<<<grid, block, shared_bytes>>>(d_image, d_temp, rows, cols, radius);
      cudaDeviceSynchronize();
      used_cuda = true;
   }
   if(!used_cuda){
#endif
      canny_port::kernel_2d(rows, cols, CANNY_LAMBDA(int c, int r) {
         float dot = 0.0f;
         float sum = 0.0f;
         for(int cc = -center; cc <= center; ++cc){
            const int src_col = c + cc;
            if(src_col >= 0 && src_col < cols){
               dot += static_cast<float>(image[r * cols + src_col]) * kernel[center + cc];
               sum += kernel[center + cc];
            }
         }
         tempim[r * cols + c] = dot / sum;
      });
#if defined(RAJA_ENABLE_CUDA)
   }
#endif
   clock_t fin_blur_x = clock();
   double secs_blur_x = (double)(fin_blur_x - ini_blur_x) / CLOCKS_PER_SEC;
   printf("Tiempo primer bloque serial: \t\t%.5g\tsegundos\n", secs_blur_x);
   /****************************************************************************
   * Blur in the y - direction.
   ****************************************************************************/
   clock_t ini_blur_y = clock();
   if(VERBOSE) printf("   Bluring the image in the Y-direction.\n");
#if defined(RAJA_ENABLE_CUDA)
   if(used_cuda){
      const float* d_temp = tempim.data(chai::ExecutionSpace::GPU);
      short int* d_out = smoothedim.data(chai::ExecutionSpace::GPU);

      dim3 block(kGaussBlockX, kGaussBlockY);
      dim3 grid((cols + block.x - 1) / block.x, (rows + block.y - 1) / block.y);
      const int radius = center;
      const size_t shared_bytes = static_cast<size_t>(block.x) * (block.y + 2 * radius) * sizeof(float);
      gaussian_blur_y_kernel<<<grid, block, shared_bytes>>>(d_temp, d_out, rows, cols, radius);
      cudaDeviceSynchronize();
   } else
#endif
   {
      canny_port::kernel_2d(rows, cols, CANNY_LAMBDA(int c, int r) {
         float dot = 0.0f;
         float sum = 0.0f;
         for(int rr = -center; rr <= center; ++rr){
            const int src_row = r + rr;
            if(src_row >= 0 && src_row < rows){
               dot += tempim[src_row * cols + c] * kernel[center + rr];
               sum += kernel[center + rr];
            }
         }
         smoothedim[r * cols + c] = static_cast<short int>(dot * BOOSTBLURFACTOR / sum + 0.5f);
      });
   }

   tempim.free();
   kernel.free();
   clock_t fin_gaussian_smooth = clock();
   double secs_gaussian_smooth = (double)(fin_gaussian_smooth - ini_gaussian_smooth) / CLOCKS_PER_SEC;
   printf("Tiempo total funcion: \t\t\t%.5g	segundos\n", secs_gaussian_smooth );
   printf("========================================================\n");
}

/*******************************************************************************
* PROCEDURE: make_gaussian_kernel
* PURPOSE: Create a one dimensional gaussian kernel.
* NAME: Mike Heath
* DATE: 2/15/96
*******************************************************************************/
void make_gaussian_kernel(float sigma, chai::ManagedArray<float>& kernel, int *windowsize)
{
   int i, center;
   float x, fx, sum=0.0;

   *windowsize = 1 + 2 * ceil(2.5 * sigma);
   center = (*windowsize) / 2;

   if(VERBOSE) printf("      The kernel has %d elements.\n", *windowsize);
   kernel = canny_port::make_work_array<float>(*windowsize);

   for(i=0;i<(*windowsize);i++){
      x = (float)(i - center);
      fx = std::exp(-0.5f*x*x/(sigma*sigma)) / (sigma * std::sqrt(6.2831853f));
      kernel[i] = fx;
      sum += fx;
   }

   for(i=0;i<(*windowsize);i++) kernel[i] /= sum;

#if defined(CHAI_ENABLE_CUDA) || defined(CHAI_ENABLE_HIP)
   kernel.registerTouch(chai::ExecutionSpace::CPU);
#endif

   if(VERBOSE){
      printf("The filter coefficients are:\n");
      for(i=0;i<(*windowsize);i++)
         printf("kernel[%d] = %f\n", i, kernel[i]);
   }
}
