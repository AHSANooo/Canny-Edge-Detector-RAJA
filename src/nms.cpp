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
   canny_port::forall(0, pixels, CANNY_LAMBDA(int pos) {
         const int rowcount = pos / ncols;
         const int colcount = pos - rowcount * ncols;
         if(rowcount == 0 || rowcount == nrows - 1 ||
            colcount == 0 || colcount == ncols - 1){
            return;
         }

         const short m00 = mag[pos];
         if(m00 == 0){
            result[pos] = (unsigned char) NOEDGE;
            return;
         }

         short z1,z2;
         const short gx = gradx[pos];
         short gy = grady[pos];
         float mag1 = 0.0f;
         float mag2 = 0.0f;
         const float xperp = -gx / ((float)m00);
         const float yperp = gy / ((float)m00);

         if(gx >= 0){
            if(gy >= 0){
                    if (gx >= gy)
                    {
                        /* 111 */
                        /* Left point */
                        z1 = mag[pos - 1];
                        z2 = mag[pos - ncols - 1];

                        mag1 = (m00 - z1)*xperp + (z2 - z1)*yperp;

                        /* Right point */
                        z1 = mag[pos + 1];
                        z2 = mag[pos + ncols + 1];

                        mag2 = (m00 - z1)*xperp + (z2 - z1)*yperp;
                    }
                    else
                    {
                        /* 110 */
                        /* Left point */
                        z1 = mag[pos - ncols];
                        z2 = mag[pos - ncols - 1];

                        mag1 = (z1 - z2)*xperp + (z1 - m00)*yperp;

                        /* Right point */
                        z1 = mag[pos + ncols];
                        z2 = mag[pos + ncols + 1];

                        mag2 = (z1 - z2)*xperp + (z1 - m00)*yperp;
                    }
                }
                else
                {
                    if (gx >= -gy)
                    {
                        /* 101 */
                        /* Left point */
                        z1 = mag[pos - 1];
                        z2 = mag[pos + ncols - 1];

                        mag1 = (m00 - z1)*xperp + (z1 - z2)*yperp;

                        /* Right point */
                        z1 = mag[pos + 1];
                        z2 = mag[pos - ncols + 1];

                        mag2 = (m00 - z1)*xperp + (z1 - z2)*yperp;
                    }
                    else
                    {
                        /* 100 */
                        /* Left point */
                        z1 = mag[pos + ncols];
                        z2 = mag[pos + ncols - 1];

                        mag1 = (z1 - z2)*xperp + (m00 - z1)*yperp;

                        /* Right point */
                        z1 = mag[pos - ncols];
                        z2 = mag[pos - ncols + 1];

                        mag2 = (z1 - z2)*xperp  + (m00 - z1)*yperp;
                    }
                }
            }
            else
            {
                if (gy >= 0)
                {
                    if (-gx >= gy)
                    {
                        /* 011 */
                        /* Left point */
                        z1 = mag[pos + 1];
                        z2 = mag[pos - ncols + 1];

                        mag1 = (z1 - m00)*xperp + (z2 - z1)*yperp;

                        /* Right point */
                        z1 = mag[pos - 1];
                        z2 = mag[pos + ncols - 1];

                        mag2 = (z1 - m00)*xperp + (z2 - z1)*yperp;
                    }
                    else
                    {
                        /* 010 */
                        /* Left point */
                        z1 = mag[pos - ncols];
                        z2 = mag[pos - ncols + 1];

                        mag1 = (z2 - z1)*xperp + (z1 - m00)*yperp;

                        /* Right point */
                        z1 = mag[pos + ncols];
                        z2 = mag[pos + ncols - 1];

                        mag2 = (z2 - z1)*xperp + (z1 - m00)*yperp;
                    }
                }
                else
                {
                    if (-gx > -gy)
                    {
                        /* 001 */
                        /* Left point */
                        z1 = mag[pos + 1];
                        z2 = mag[pos + ncols + 1];

                        mag1 = (z1 - m00)*xperp + (z1 - z2)*yperp;

                        /* Right point */
                        z1 = mag[pos - 1];
                        z2 = mag[pos - ncols - 1];

                        mag2 = (z1 - m00)*xperp + (z1 - z2)*yperp;
                    }
                    else
                    {
                        /* 000 */
                        /* Left point */
                        z1 = mag[pos + ncols];
                        z2 = mag[pos + ncols + 1];

                        mag1 = (z2 - z1)*xperp + (m00 - z1)*yperp;

                        /* Right point */
                        z1 = mag[pos - ncols];
                        z2 = mag[pos - ncols - 1];

                        mag2 = (z2 - z1)*xperp + (m00 - z1)*yperp;
                    }
                }
            }

            /* Now determine if the current point is a maximum point */

            if ((mag1 > 0.0) || (mag2 > 0.0))
            {
                result[pos] = (unsigned char) NOEDGE;
            }
            else
            {
                if (mag2 == 0.0)
                    result[pos] = (unsigned char) NOEDGE;
                else
                    result[pos] = (unsigned char) POSSIBLE_EDGE;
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
