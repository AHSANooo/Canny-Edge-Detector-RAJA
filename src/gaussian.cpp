#include "gaussian.hpp"
#include <cmath>
#define VERBOSE 0
#define BOOSTBLURFACTOR 90.0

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
   clock_t fin_blur_x = clock();
   double secs_blur_x = (double)(fin_blur_x - ini_blur_x) / CLOCKS_PER_SEC;
   printf("Tiempo primer bloque serial: \t\t%.5g	segundos\n", secs_blur_x);
   /****************************************************************************
   * Blur in the y - direction.
   ****************************************************************************/
   clock_t ini_blur_y = clock();
   if(VERBOSE) printf("   Bluring the image in the Y-direction.\n");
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
   clock_t fin_blur_y = clock();
   double secs_blur_y = (double)(fin_blur_y - ini_blur_y) / CLOCKS_PER_SEC;
   printf("Tiempo segundo bloque serial: \t\t%.5g	segundos\n", secs_blur_y);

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
