#include "hysteresis.hpp"
#include <utility>
#define VERBOSE 0
#define NOEDGE 255
#define POSSIBLE_EDGE 128
#define EDGE 0



/*******************************************************************************
* PROCEDURE: apply_hysteresis
* PURPOSE: This routine finds edges that are above some high threshhold or
* are connected to a high pixel by a path of pixels greater than a low
* threshold.
* NAME: Mike Heath
* DATE: 2/15/96
*******************************************************************************/
void apply_hysteresis(const chai::ManagedArray<short int>& mag, const chai::ManagedArray<unsigned char>& nms, int rows, int cols,
	float tlow, float thigh, chai::ManagedArray<unsigned char>& edge)
{
    printf("\n==================== Appy_Hysteresis ===================\n" );
    clock_t ini_hyst,fin_hyst;
    ini_hyst = clock();
   int r, numedges, highcount, lowthreshold, highthreshold,
       hist[32768];
   short int maximum_mag = 0;
   const int pixels = rows * cols;

   /****************************************************************************
   * Clear the output map. Threshold categories are assigned after computing
   * histogram-derived high/low values.
   ****************************************************************************/
   clock_t ini_hyst_first_for,fin_hyst_first_for;
   ini_hyst_first_for = clock();

   canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
      edge[idx] = NOEDGE;
   });

   fin_hyst_first_for = clock();
   double secs_hyst_first_for = (double)(fin_hyst_first_for - ini_hyst_first_for) / CLOCKS_PER_SEC;
   printf("Tiempo primer bloque serial: \t\t%.5g\tsegundos\n", secs_hyst_first_for);


   if(rows > 0 && cols > 0){
      canny_port::kernel_2d(rows, cols, CANNY_LAMBDA(int c, int r) {
         if(r == 0 || r == rows - 1 || c == 0 || c == cols - 1){
            edge[r * cols + c] = NOEDGE;
         }
      });
   }

   /****************************************************************************
   * Compute the histogram of the magnitude image. Then use the histogram to
   * compute hysteresis thresholds.
   ****************************************************************************/
   chai::ManagedArray<int> d_hist = canny_port::make_work_array<int>(32768);
   canny_port::forall(0, 32768, CANNY_LAMBDA(int i) {
      d_hist[i] = 0;
   });

   clock_t ini_hyst_fourth_for,fin_hyst_fourth_for;
   ini_hyst_fourth_for = clock();

   canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
      if(nms[idx] == POSSIBLE_EDGE){
         int bin = mag[idx];
         if(bin < 0) bin = 0;
         if(bin > 32767) bin = 32767;
         RAJA::atomicAdd<RAJA::auto_atomic>(&d_hist[bin], 1);
      }
   });

   d_hist.move(chai::CPU);
   for(r = 0; r < 32768; r++) hist[r] = d_hist[r];
   d_hist.free();

   fin_hyst_fourth_for = clock();
   double secs_hyst_fourth_for = (double)(fin_hyst_fourth_for - ini_hyst_fourth_for) / CLOCKS_PER_SEC;
   printf("Tiempo segundo bloque serial: \t\t%.5g\tsegundos\n", secs_hyst_fourth_for);
   /****************************************************************************
   * Compute the number of pixels that passed the nonmaximal suppression.
   ****************************************************************************/
   for(r=1,numedges=0;r<32768;r++){
      if(hist[r] != 0) maximum_mag = r;
      numedges += hist[r];
   }

   if(numedges == 0){
      canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
         edge[idx] = NOEDGE;
      });
      printf("Tiempo tercer bloque serial: \t\t0\tsegundos\n");
      printf("Tiempo cuarto bloque serial: \t\t0\tsegundos\n");
      fin_hyst = clock();
      double secs_hyst = (double)(fin_hyst - ini_hyst) / CLOCKS_PER_SEC;
      printf("Tiempo total funcion: \t\t\t%.5g\tsegundos\n", secs_hyst);
      printf("========================================================\n");
      return;
   }

   highcount = (int)(numedges * thigh + 0.5);

   /****************************************************************************
   * Compute the high threshold value as the (100 * thigh) percentage point
   * in the magnitude of the gradient histogram of all the pixels that passes
   * non-maximal suppression. Then calculate the low threshold as a fraction
   * of the computed high threshold value. John Canny said in his paper
   * "A Computational Approach to Edge Detection" that "The ratio of the
   * high to low threshold in the implementation is in the range two or three
   * to one." That means that in terms of this implementation, we should
   * choose tlow ~= 0.5 or 0.33333.
   ****************************************************************************/
   r = 1;
   numedges = hist[1];
   while((r<(maximum_mag-1)) && (numedges < highcount)){
      r++;
      numedges += hist[r];
   }
   highthreshold = r;
   lowthreshold = (int)(highthreshold * tlow + 0.5);

   if(VERBOSE){
      printf("The input low and high fractions of %f and %f computed to\n",
	 tlow, thigh);
      printf("magnitude of the gradient threshold values of: %d %d\n",
	 lowthreshold, highthreshold);
   }

   /****************************************************************************
   * Classify non-maximal suppression candidates using double thresholds.
   * This keeps the histogram pass correct while avoiding a second serial scan
   * over all candidates during edge following.
   ****************************************************************************/
   canny_port::kernel_2d(rows, cols, CANNY_LAMBDA(int c, int r) {
      const int idx = r * cols + c;
      if(r == 0 || r == rows - 1 || c == 0 || c == cols - 1 ||
         nms[idx] != POSSIBLE_EDGE){
         edge[idx] = NOEDGE;
      }
      else if(mag[idx] >= highthreshold){
         edge[idx] = EDGE;
      }
      else if(mag[idx] > lowthreshold){
         edge[idx] = POSSIBLE_EDGE;
      }
      else{
         edge[idx] = NOEDGE;
      }
   });

   /****************************************************************************
   * Parallel connected-components labeling for hysteresis.
   ****************************************************************************/
   clock_t ini_hyst_fiveth_for,fin_hyst_fiveth_for;
   ini_hyst_fiveth_for = clock();

   chai::ManagedArray<int> labels = canny_port::make_work_array<int>(pixels);
   chai::ManagedArray<int> next_labels = canny_port::make_work_array<int>(pixels);
   chai::ManagedArray<int> strong = canny_port::make_work_array<int>(pixels);

   canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
      const int label = (edge[idx] == NOEDGE) ? -1 : idx;
      labels[idx] = label;
      next_labels[idx] = label;
      strong[idx] = 0;
   });

#if defined(RAJA_ENABLE_CUDA)
   using reduce_policy = RAJA::cuda_reduce;
#elif defined(RAJA_ENABLE_OPENMP)
   using reduce_policy = RAJA::omp_reduce;
#else
   using reduce_policy = RAJA::seq_reduce;
#endif

   const int max_iters = rows + cols;
   for(int iter = 0; iter < max_iters; ++iter){
      RAJA::ReduceSum<reduce_policy, int> changes(0);
      canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
         int label = labels[idx];
         if(label < 0){
            next_labels[idx] = -1;
            return;
         }

         int r = idx / cols;
         int c = idx % cols;
         int min_label = label;

         if(r > 0){
            const int up = idx - cols;
            if(labels[up] >= 0 && labels[up] < min_label) min_label = labels[up];
            if(c > 0){
               const int up_left = up - 1;
               if(labels[up_left] >= 0 && labels[up_left] < min_label) min_label = labels[up_left];
            }
            if(c + 1 < cols){
               const int up_right = up + 1;
               if(labels[up_right] >= 0 && labels[up_right] < min_label) min_label = labels[up_right];
            }
         }
         if(c > 0){
            const int left = idx - 1;
            if(labels[left] >= 0 && labels[left] < min_label) min_label = labels[left];
         }
         if(c + 1 < cols){
            const int right = idx + 1;
            if(labels[right] >= 0 && labels[right] < min_label) min_label = labels[right];
         }
         if(r + 1 < rows){
            const int down = idx + cols;
            if(labels[down] >= 0 && labels[down] < min_label) min_label = labels[down];
            if(c > 0){
               const int down_left = down - 1;
               if(labels[down_left] >= 0 && labels[down_left] < min_label) min_label = labels[down_left];
            }
            if(c + 1 < cols){
               const int down_right = down + 1;
               if(labels[down_right] >= 0 && labels[down_right] < min_label) min_label = labels[down_right];
            }
         }

         next_labels[idx] = min_label;
         if(min_label != label){
            changes += 1;
         }
      });

      if(changes.get() == 0){
         break;
      }

      std::swap(labels, next_labels);
   }

   canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
      if(edge[idx] == EDGE){
         const int label = labels[idx];
         if(label >= 0){
            RAJA::atomicAdd<RAJA::auto_atomic>(&strong[label], 1);
         }
      }
   });

   canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
      const int label = labels[idx];
      if(label >= 0 && strong[label] > 0){
         edge[idx] = EDGE;
      } else {
         edge[idx] = NOEDGE;
      }
   });

   labels.free();
   next_labels.free();
   strong.free();

   fin_hyst_fiveth_for = clock();
   double secs_hyst_fiveth_for = (double)(fin_hyst_fiveth_for - ini_hyst_fiveth_for) / CLOCKS_PER_SEC;
   printf("Tiempo tercer bloque serial: \t\t%.5g\tsegundos\n", secs_hyst_fiveth_for);

   /****************************************************************************
   * Set all the remaining possible edges to non-edges.
   ****************************************************************************/
   clock_t ini_hyst_sixth_for,fin_hyst_sixth_for;
   ini_hyst_sixth_for = clock();
   canny_port::forall(0, pixels, CANNY_LAMBDA(int idx) {
      if(edge[idx] != EDGE) edge[idx] = NOEDGE;
   });
   fin_hyst_sixth_for = clock();
   double secs_hyst_sixth_for = (double)(fin_hyst_sixth_for - ini_hyst_sixth_for) / CLOCKS_PER_SEC;
   printf("Tiempo cuarto bloque serial: \t\t%.5g\tsegundos\n", secs_hyst_sixth_for);

   fin_hyst = clock();
   double secs_hyst = (double)(fin_hyst - ini_hyst) / CLOCKS_PER_SEC;
   printf("Tiempo total funcion: \t\t\t%.5g	segundos\n", secs_hyst);
   printf("========================================================\n");
}
