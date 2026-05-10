#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "pgm_io.hpp"
#include "gaussian.hpp"
#include "derivative.hpp"
#include "nms.hpp"
#include "nms.hpp"
#include "hysteresis.hpp"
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

   /****************************************************************************
   * Perform the edge detection. All of the work takes place here.
   ****************************************************************************/
   if(VERBOSE) printf("Starting Canny edge detection.\n");
   if(dirfilename != NULL){
      snprintf(composedfname, sizeof(composedfname), "%s_s_%3.2f_l_%3.2f_h_%3.2f.fim", infilename,
      sigma, tlow, thigh);
      dirfilename = composedfname;
   }
   CANNY_REGION_START("Canny_Total");
   canny(image, rows, cols, sigma, tlow, thigh, edge, dirfilename);
   CANNY_REGION_STOP();

   /****************************************************************************
   * Write out the edge image to a file.
   ****************************************************************************/
   snprintf(outfilename, sizeof(outfilename), "imagen_serial.pgm");
   // sprintf(outfilename, "%s_s_%3.2f_l_%3.2f_h_%3.2f.pgm", infilename,
   //    sigma, tlow, thigh);
   if(VERBOSE) printf("Writing the edge iname in the file %s.\n", outfilename);
   if(write_pgm_image(outfilename, edge, rows, cols, "", 255) == 0){
      fprintf(stderr, "Error writing the edge image, %s.\n", outfilename);
      exit(1);
   }
   image.free();
   edge.free();
   total_timer.stop();
   printf("\nTiempo total del programa: %.5g segundos\n\n", total_timer.elapsed());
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
   edge = canny_port::make_host_array<unsigned char>(rows*cols);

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
