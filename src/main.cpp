#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <cmath>
#include <climits>
#include <string>
#include <vector>
#include <numeric>
#include <cstdlib>
#include <cstring>
#include "pgm_io.hpp"
#include "gaussian.hpp"
#include "derivative.hpp"
#include "nms.hpp"
#include "nms.hpp"
#include "hysteresis.hpp"
#include "canny_portability.hpp"
#include "RAJA/util/Timer.hpp"

#if defined(RAJA_ENABLE_CUDA_NEEDS_LINKING_WHICH_IS_NOT_SET_UP)
#include <nvToolsExt.h>
#define CANNY_REGION_START(name) nvtxRangePushA(name)
#define CANNY_REGION_STOP() nvtxRangePop()
#else
#define CANNY_REGION_START(name)
#define CANNY_REGION_STOP()
#endif

#define VERBOSE 0

static int parse_env_int(const char* name, int default_value)
{
   const char* value = std::getenv(name);
   if(value == nullptr || *value == '\0') return default_value;
   char* end = nullptr;
   long parsed = std::strtol(value, &end, 10);
   if(end == value || *end != '\0') return default_value;
   if(parsed < 0) return default_value;
   if(parsed > INT_MAX) return default_value;
   return static_cast<int>(parsed);
}

static void compute_stats(const std::vector<double>& values, double* mean, double* stdev)
{
   if(values.empty()){
      *mean = 0.0;
      *stdev = 0.0;
      return;
   }
   double sum = std::accumulate(values.begin(), values.end(), 0.0);
   *mean = sum / static_cast<double>(values.size());
   if(values.size() < 2){
      *stdev = 0.0;
      return;
   }
   double accum = 0.0;
   for(double v : values){
      double diff = v - *mean;
      accum += diff * diff;
   }
   *stdev = std::sqrt(accum / static_cast<double>(values.size() - 1));
}

static const char* compiler_name()
{
#if defined(__clang__)
   return "Clang";
#elif defined(__GNUC__)
   return "GCC";
#elif defined(_MSC_VER)
   return "MSVC";
#else
   return "Unknown";
#endif
}

static const char* backend_name()
{
#if defined(RAJA_ENABLE_CUDA)
   return "CUDA";
#elif defined(RAJA_ENABLE_HIP)
   return "HIP";
#elif defined(RAJA_ENABLE_OPENMP)
   return "OpenMP";
#else
   return "SEQ";
#endif
}

void canny(const chai::ManagedArray<unsigned char>& image, int rows, int cols, float sigma, float tlow, float thigh, chai::ManagedArray<unsigned char>& edge, const char *fname);


int main(int argc, char *argv[])
{
    printf("\n********************************************************\n");
    printf("********************* CANNY SERIAL *********************\n");
    printf("********************************************************\n");
   const char *infilename = NULL;  /* Name of the input image */
   const char *dirfilename = NULL; /* Name of the output gradient direction image */
   char outfilename[128];    /* Name of the output "edge" image */
   char composedfname[128];  /* Name of the output "direction" image */
   chai::ManagedArray<unsigned char> image;     /* The input image */
   chai::ManagedArray<unsigned char> edge;      /* The output edge image */
   int rows, cols;           /* The dimensions of the image. */
   float sigma,              /* Standard deviation of the gaussian kernel. */
	 tlow,               /* Fraction of the high threshold in hysteresis. */
	 thigh;              /* High hysteresis threshold control. The actual
			        threshold is the (100 * thigh) percentage point
			        in the histogram of the magnitude of the
			        gradient image that passes non-maximal
			        suppression. */

   RAJA::Timer total_timer;
   total_timer.start();
   const int warmup_iterations = parse_env_int("CANNY_WARMUP", 0);
   int measured_iterations = parse_env_int("CANNY_ITERATIONS", 1);
   if(measured_iterations < 1) measured_iterations = 1;
   const int total_iterations = warmup_iterations + measured_iterations;
   /****************************************************************************
   * Get the command line arguments.
   ****************************************************************************/
   if(argc < 5){
   fprintf(stderr,"\n<USAGE> %s image sigma tlow thigh [writedirim]\n",argv[0]);
      fprintf(stderr,"\n      image:      An image to process. Must be in ");
      fprintf(stderr,"PGM format.\n");
      fprintf(stderr,"      sigma:      Standard deviation of the gaussian");
      fprintf(stderr," blur kernel.\n");
      fprintf(stderr,"      tlow:       Fraction (0.0-1.0) of the high ");
      fprintf(stderr,"edge strength threshold.\n");
      fprintf(stderr,"      thigh:      Fraction (0.0-1.0) of the distribution");
      fprintf(stderr," of non-zero edge\n                  strengths for ");
      fprintf(stderr,"hysteresis. The fraction is used to compute\n");
      fprintf(stderr,"                  the high edge strength threshold.\n");
      fprintf(stderr,"      writedirim: Optional argument to output ");
      fprintf(stderr,"a floating point");
      fprintf(stderr," direction image.\n\n");
      exit(1);
   }

   infilename = argv[1];
   sigma = atof(argv[2]);
   tlow = atof(argv[3]);
   thigh = atof(argv[4]);
   if(sigma <= 0.0f || tlow < 0.0f || tlow > 1.0f || thigh < 0.0f || thigh > 1.0f){
      fprintf(stderr, "sigma must be positive and thresholds must be in [0, 1].\n");
      exit(1);
   }

   if(argc == 6) dirfilename = infilename;
   else dirfilename = NULL;

   /****************************************************************************
   * Read in the image. This read function allocates memory for the image.
   ****************************************************************************/
   if(VERBOSE) printf("Reading the image %s.\n", infilename);
   if(read_pgm_image(infilename, image, &rows, &cols) == 0){
      fprintf(stderr, "Error reading the input image, %s.\n", infilename);
      exit(1);
   }
   std::string command_line;
   for(int i = 0; i < argc; ++i){
      if(i > 0) command_line += " ";
      command_line += argv[i];
   }

   /****************************************************************************
   * Warm up GPU / Unified Memory Transfer
   ****************************************************************************/
   canny_port::forall(0, rows * cols, CANNY_LAMBDA(int idx) {
       (void)image[idx];
   });

   /****************************************************************************
   * Perform the edge detection. All of the work takes place here.
   ****************************************************************************/
   if(VERBOSE) printf("Starting Canny edge detection.\n");
   if(dirfilename != NULL){
      snprintf(composedfname, sizeof(composedfname), "%s_s_%3.2f_l_%3.2f_h_%3.2f.fim", infilename,
      sigma, tlow, thigh);
      dirfilename = composedfname;
   }
   std::vector<double> kernel_times;
   kernel_times.reserve(static_cast<size_t>(measured_iterations));
   for(int iter = 0; iter < total_iterations; ++iter){
      const char* run_dirfilename = (iter == total_iterations - 1) ? dirfilename : NULL;
      RAJA::Timer kernel_timer;
      kernel_timer.start();
      CANNY_REGION_START("Canny_Total");
      canny(image, rows, cols, sigma, tlow, thigh, edge, run_dirfilename);
      CANNY_REGION_STOP();
      kernel_timer.stop();
      if(iter >= warmup_iterations){
         kernel_times.push_back(kernel_timer.elapsed());
      }
      if(iter < total_iterations - 1){
         edge.free();
      }
   }
   double kernel_mean = 0.0;
   double kernel_stdev = 0.0;
   compute_stats(kernel_times, &kernel_mean, &kernel_stdev);

   /****************************************************************************
   * Write out the edge image to a file.
   ****************************************************************************/
   snprintf(outfilename, sizeof(outfilename), "imagen_serial.pgm");
   // sprintf(outfilename, "%s_s_%3.2f_l_%3.2f_h_%3.2f.pgm", infilename,
   //    sigma, tlow, thigh);
   if(VERBOSE) printf("Writing the edge iname in the file %s.\n", outfilename);
   edge.move(chai::CPU);
   if(write_pgm_image(outfilename, edge, rows, cols, "", 255) == 0){
      fprintf(stderr, "Error writing the edge image, %s.\n", outfilename);
      exit(1);
   }
   image.free();
   edge.free();
   total_timer.stop();
   printf("\nTiempo total del programa: %.5g segundos\n\n", total_timer.elapsed());
   printf("Performance_Portability_Metrics:\n");
   printf("  application: CannyEdgeDetector\n");
   printf("  programming_model: RAJA\n");
   printf("  backend: %s\n", backend_name());
   printf("  platform: %s\n", (std::strcmp(backend_name(), "SEQ") == 0 || std::strcmp(backend_name(), "OpenMP") == 0) ? "CPU" : "GPU");
   printf("  device_model: N/A\n");
   printf("  compiler: %s\n", compiler_name());
   printf("  compiler_version: %s\n", __VERSION__);
#if defined(__OPTIMIZE__)
   printf("  optimization: on\n");
#else
   printf("  optimization: off\n");
#endif
   printf("  driver_version: N/A\n");
   printf("  runtime_version: N/A\n");
   printf("  command_line: %s\n", command_line.c_str());
   printf("  input_image: %s\n", infilename);
   printf("  problem_rows: %d\n", rows);
   printf("  problem_cols: %d\n", cols);
   printf("  sigma: %.6g\n", sigma);
   printf("  tlow: %.6g\n", tlow);
   printf("  thigh: %.6g\n", thigh);
   printf("  warmup_iterations: %d\n", warmup_iterations);
   printf("  measured_iterations: %d\n", measured_iterations);
   printf("  avg_kernel_time_seconds: %.6f\n", kernel_mean);
   printf("  stddev_kernel_time_seconds: %.6f\n", kernel_stdev);
   printf("  data_transfer_time_seconds: %.6f\n", 0.0);
   printf("  total_time_seconds: %.6f\n", total_timer.elapsed());
   printf("  flops_total: N/A\n");
   printf("  bytes_transferred: N/A\n");
   printf("  arithmetic_intensity: N/A\n");
   printf("  achieved_flops_per_second: N/A\n");
   printf("  theoretical_peak_flops_per_second: N/A\n");
   printf("  theoretical_peak_bandwidth_bytes_per_second: N/A\n");
   return 0;
}

/*******************************************************************************
* PROCEDURE: canny
* PURPOSE: To perform canny edge detection.
* NAME: Mike Heath
* DATE: 2/15/96
*******************************************************************************/
void canny(const chai::ManagedArray<unsigned char>& image, int rows, int cols, float sigma,
         float tlow, float thigh, chai::ManagedArray<unsigned char>& edge, const char *fname)
{
   FILE *fpdir=NULL;          /* File to write the gradient image to.     */
   chai::ManagedArray<unsigned char> nms;        /* Points that are local maximal magnitude. */
   chai::ManagedArray<short int> smoothedim,     /* The image after gaussian smoothing.      */
             delta_x,        /* The first devivative image, x-direction. */
             delta_y,        /* The first derivative image, y-direction. */
             magnitude;      /* The magnitude of the gadient image.      */
   chai::ManagedArray<float> dir_radians;   /* Gradient direction image.                */

   /****************************************************************************
   * Perform gaussian smoothing on the image using the input standard
   * deviation.
   ****************************************************************************/
   if(VERBOSE) printf("Smoothing the image using a gaussian kernel.\n");
   RAJA::Timer stage_timer;
   stage_timer.start();
   CANNY_REGION_START("Gaussian_Smooth");
   gaussian_smooth(image, rows, cols, sigma, smoothedim);
   CANNY_REGION_STOP();
   stage_timer.stop();
   printf("Gaussian_Smooth: %.5g seconds\n", stage_timer.elapsed());

   /****************************************************************************
   * Compute the first derivative in the x and y directions.
   ****************************************************************************/
   if(VERBOSE) printf("Computing the X and Y first derivatives.\n");
   stage_timer.reset();
   stage_timer.start();
   CANNY_REGION_START("Derivate_x_y");
   derrivative_x_y(smoothedim, rows, cols, delta_x, delta_y);
   CANNY_REGION_STOP();
   stage_timer.stop();
   printf("Derivate_x_y: %.5g seconds\n", stage_timer.elapsed());

   /****************************************************************************
   * This option to write out the direction of the edge gradient was added
   * to make the information available for computing an edge quality figure
   * of merit.
   ****************************************************************************/
   if(fname != NULL){
      /*************************************************************************
      * Compute the direction up the gradient, in radians that are
      * specified counteclockwise from the positive x-axis.
      *************************************************************************/
      radian_direction(delta_x, delta_y, rows, cols, dir_radians, -1, -1);

      /*************************************************************************
      * Write the gradient direction image out to a file.
      *************************************************************************/
      if((fpdir = fopen(fname, "wb")) == NULL){
         fprintf(stderr, "Error opening the file %s for writing.\n", fname);
         exit(1);
      }
      dir_radians.move(chai::CPU);
      fwrite(dir_radians.data(chai::ExecutionSpace::CPU), sizeof(float), rows*cols, fpdir);
      fclose(fpdir);
      dir_radians.free();
   }

   /****************************************************************************
   * Compute the magnitude of the gradient.
   ****************************************************************************/
   if(VERBOSE) printf("Computing the magnitude of the gradient.\n");
   stage_timer.reset();
   stage_timer.start();
   CANNY_REGION_START("Magnitude_x_y");
   magnitude_x_y(delta_x, delta_y, rows, cols, magnitude);
   CANNY_REGION_STOP();
   stage_timer.stop();
   printf("Magnitude_x_y: %.5g seconds\n", stage_timer.elapsed());

   /****************************************************************************
   * Perform non-maximal suppression.
   ****************************************************************************/
   if(VERBOSE) printf("Doing the non-maximal suppression.\n");
   nms = canny_port::make_work_array<unsigned char>(rows*cols);

   stage_timer.reset();
   stage_timer.start();
   CANNY_REGION_START("Non_Max_Supp");
   non_max_supp(magnitude, delta_x, delta_y, rows, cols, nms);
   CANNY_REGION_STOP();
   stage_timer.stop();
   printf("Non_Max_Supp: %.5g seconds\n", stage_timer.elapsed());

   /****************************************************************************
   * Use hysteresis to mark the edge pixels.
   ****************************************************************************/
   if(VERBOSE) printf("Doing hysteresis thresholding.\n");
   edge = canny_port::make_work_array<unsigned char>(rows*cols);

   stage_timer.reset();
   stage_timer.start();
   CANNY_REGION_START("Apply_Hysteresis");
   apply_hysteresis(magnitude, nms, rows, cols, tlow, thigh, edge);
   CANNY_REGION_STOP();
   stage_timer.stop();
   printf("Apply_Hysteresis: %.5g seconds\n", stage_timer.elapsed());

   /****************************************************************************
   * Free all of the memory that we allocated except for the edge image that
   * is still being used to store out result.
   ****************************************************************************/
   smoothedim.free();
   delta_x.free();
   delta_y.free();
   magnitude.free();
   nms.free();
}
