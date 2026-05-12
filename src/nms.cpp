#include "nms.hpp"
#define VERBOSE 0
#define NOEDGE 255
#define POSSIBLE_EDGE 128
#define EDGE 0

/*******************************************************************************
* PROCEDURE: non_max_supp
* PURPOSE: This routine applies non-maximal suppression to the magnitude of
* the gradient image.
* NAME: Mike Heath
* DATE: 2/15/96
*******************************************************************************/
void non_max_supp(const chai::ManagedArray<short>& mag, const chai::ManagedArray<short>& gradx, const chai::ManagedArray<short>& grady, int nrows, int ncols,
    chai::ManagedArray<unsigned char>& result)
{
    printf("\n===================== Non_Max_Supp =====================\n" );
    clock_t ini_non_max_supp = clock();
    const int pixels = nrows * ncols;

   /****************************************************************************
   * Initialize the result image to non-edges before marking possible edges.
   ****************************************************************************/
    canny_port::forall(0, pixels, CANNY_LAMBDA(int pos) {
        result[pos] = (unsigned char) NOEDGE;
    });

   /****************************************************************************
   * Suppress non-maximum points.
   ****************************************************************************/
   clock_t ini_non_max,fin_non_max;
   ini_non_max = clock();
   canny_port::kernel_2d(nrows, ncols, CANNY_LAMBDA(int colcount, int rowcount) {
         const int pos = rowcount * ncols + colcount;
         if(rowcount == 0 || rowcount == nrows - 1 ||
            colcount == 0 || colcount == ncols - 1){
            return;
         }

         const short m00 = mag[pos];
         if(m00 == 0){
            result[pos] = (unsigned char) NOEDGE;
            return;
         }

         const int gx = static_cast<int>(gradx[pos]);
         const int gy = static_cast<int>(grady[pos]);
         const int agx = (gx >= 0) ? gx : -gx;
         const int agy = (gy >= 0) ? gy : -gy;

         int mag1 = 0;
         int mag2 = 0;

         if(agx >= agy){
            if(agy * 2 <= agx){
               mag1 = mag[pos - 1];
               mag2 = mag[pos + 1];
            } else {
               if((gx >= 0 && gy >= 0) || (gx < 0 && gy < 0)){
                  mag1 = mag[pos - ncols - 1];
                  mag2 = mag[pos + ncols + 1];
               } else {
                  mag1 = mag[pos - ncols + 1];
                  mag2 = mag[pos + ncols - 1];
               }
            }
         } else {
            if(agx * 2 <= agy){
               mag1 = mag[pos - ncols];
               mag2 = mag[pos + ncols];
            } else {
               if((gx >= 0 && gy >= 0) || (gx < 0 && gy < 0)){
                  mag1 = mag[pos - ncols - 1];
                  mag2 = mag[pos + ncols + 1];
               } else {
                  mag1 = mag[pos - ncols + 1];
                  mag2 = mag[pos + ncols - 1];
               }
            }
         }

         if(m00 >= mag1 && m00 >= mag2){
            result[pos] = (unsigned char) POSSIBLE_EDGE;
         } else {
            result[pos] = (unsigned char) NOEDGE;
         }
   });
    fin_non_max = clock();
    double secs_non_max = (double)(fin_non_max - ini_non_max) / CLOCKS_PER_SEC;
    printf("Tiempo bloque serial: \t\t\t%.5g    segundos\n", secs_non_max);

    clock_t fin_non_max_supp = clock();
    double secs_non_max_supp = (double)(fin_non_max_supp - ini_non_max_supp) / CLOCKS_PER_SEC;
    printf("Tiempo total funcion: \t\t\t%.5g    segundos\n", secs_non_max_supp );
    printf("========================================================\n");
}
