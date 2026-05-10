#include "derivative.hpp"
#include <cmath>
#define VERBOSE 0

/*******************************************************************************
* Procedure: radian_direction
* Purpose: To compute a direction of the gradient image from component dx and
* dy images. Because not all derriviatives are computed in the same way, this
* code allows for dx or dy to have been calculated in different ways.
*
* FOR X:  xdirtag = -1  for  [-1 0  1]
*         xdirtag =  1  for  [ 1 0 -1]
*
* FOR Y:  ydirtag = -1  for  [-1 0  1]'
*         ydirtag =  1  for  [ 1 0 -1]'
*
* The resulting angle is in radians measured counterclockwise from the
* xdirection. The angle points "up the gradient".
*******************************************************************************/
void radian_direction(const chai::ManagedArray<short int>& delta_x, const chai::ManagedArray<short int>& delta_y, int rows,
    int cols, chai::ManagedArray<float>& dir_radians, int xdirtag, int ydirtag)
{
   const int pixels = rows * cols;

   /****************************************************************************
   * Allocate an image to store the direction of the gradient.
   ****************************************************************************/
   dir_radians = canny_port::make_work_array<float>(pixels);

   canny_port::forall(0, pixels, CANNY_LAMBDA(int pos) {
      double dx = (double)delta_x[pos];
      double dy = (double)delta_y[pos];

      if(xdirtag == 1) dx = -dx;
      if(ydirtag == -1) dy = -dy;

      dir_radians[pos] = (float)angle_radians(dx, dy);
   });
}

/*******************************************************************************
* FUNCTION: angle_radians
* PURPOSE: This procedure computes the angle of a vector with components x and
* y. It returns this angle in radians with the answer being in the range
* 0 <= angle <2*PI.
*******************************************************************************/
double angle_radians(double x, double y)
{
   double xu, yu, ang;

   xu = fabs(x);
   yu = fabs(y);

   if((xu == 0) && (yu == 0)) return(0);

   ang = atan(yu/xu);

   if(x >= 0){
      if(y >= 0) return(ang);
      else return(2*M_PI - ang);
   }
   else{
      if(y >= 0) return(M_PI - ang);
      else return(M_PI + ang);
   }
}

/*******************************************************************************
* PROCEDURE: magnitude_x_y
* PURPOSE: Compute the magnitude of the gradient. This is the square root of
* the sum of the squared derivative values.
* NAME: Mike Heath
* DATE: 2/15/96
*******************************************************************************/
void magnitude_x_y(const chai::ManagedArray<short int>& delta_x, const chai::ManagedArray<short int>& delta_y, int rows, int cols,
        chai::ManagedArray<short int>& magnitude)
{
   const int pixels = rows * cols;

   /****************************************************************************
   * Allocate an image to store the magnitude of the gradient.
   ****************************************************************************/
   magnitude = canny_port::make_work_array<short int>(pixels);

   canny_port::forall(0, pixels, CANNY_LAMBDA(int pos) {
      const int sq1 = (int)delta_x[pos] * (int)delta_x[pos];
      const int sq2 = (int)delta_y[pos] * (int)delta_y[pos];
      magnitude[pos] = (short)(0.5f + sqrtf((float)sq1 + (float)sq2));
   });

}

/*******************************************************************************
* PROCEDURE: derrivative_x_y
* PURPOSE: Compute the first derivative of the image in both the x any y
* directions. The differential filters that are used are:
*
*                                          -1
*         dx =  -1 0 +1     and       dy =  0
*                                          +1
*
* NAME: Mike Heath
* DATE: 2/15/96
*******************************************************************************/
void derrivative_x_y(const chai::ManagedArray<short int>& smoothedim, int rows, int cols,
        chai::ManagedArray<short int>& delta_x, chai::ManagedArray<short int>& delta_y)
{
    printf("\n===================== Derivate_x_y =====================\n");
   clock_t ini_derivate,fin_derivate;
   ini_derivate = clock();
   const int pixels = rows * cols;

   /****************************************************************************
   * Allocate images to store the derivatives.
   ****************************************************************************/
   delta_x = canny_port::make_work_array<short int>(pixels);
   delta_y = canny_port::make_work_array<short int>(pixels);

   if(rows <= 0 || cols <= 0){
      return;
   }

   /****************************************************************************
   * Compute the x-derivative. Adjust the derivative at the borders to avoid
   * losing pixels.
   ****************************************************************************/
   clock_t ini_derivate_x, fin_derivate_x;
   ini_derivate_x = clock();
   if(VERBOSE) printf("   Computing the X-direction derivative.\n");
   canny_port::kernel_2d(rows, cols, CANNY_LAMBDA(int c, int r) {
      const int pos = r * cols + c;
      if(cols == 1){
         delta_x[pos] = 0;
      }
      else if(c == 0){
         delta_x[pos] = smoothedim[pos + 1] - smoothedim[pos];
      }
      else if(c == cols - 1){
         delta_x[pos] = smoothedim[pos] - smoothedim[pos - 1];
      }
      else{
         delta_x[pos] = smoothedim[pos + 1] - smoothedim[pos - 1];
      }
   });
   fin_derivate_x = clock();
   double secs_derivate_x = (double)(fin_derivate_x - ini_derivate_x) / CLOCKS_PER_SEC;
   printf("Tiempo primer bloque serial: \t\t%.5g	segundos\n", secs_derivate_x);

   /****************************************************************************
   * Compute the y-derivative. Adjust the derivative at the borders to avoid
   * losing pixels.
   ****************************************************************************/
   clock_t ini_derivate_y, fin_derivate_y;
   ini_derivate_y = clock();
   if(VERBOSE) printf("   Computing the Y-direction derivative.\n");
   // for(c=0;c<cols;c++){
   //    pos = c;
   //    delta_y[pos] = smoothedim[pos+cols] - smoothedim[pos];
   //    pos += cols;
   //    for(r=1;r<(rows-1);r++,pos+=cols){
   //       delta_y[pos] = smoothedim[pos+cols] - smoothedim[pos-cols];
   //    }
   //    delta_y[pos] = smoothedim[pos] - smoothedim[pos-cols];
   // }
   //

   canny_port::kernel_2d(rows, cols, CANNY_LAMBDA(int c, int r) {
      const int pos = r * cols + c;
      if(rows == 1){
         delta_y[pos] = 0;
      }
      else if(r == 0){
         delta_y[pos] = smoothedim[pos + cols] - smoothedim[pos];
      }
      else if(r == rows - 1){
         delta_y[pos] = smoothedim[pos] - smoothedim[pos - cols];
      }
      else{
         delta_y[pos] = smoothedim[pos + cols] - smoothedim[pos - cols];
      }
   });

   // for(int i=0;i<10;i++){printf("%d - ",smoothedim[i]);}

   fin_derivate_y = clock();
   double secs_derivate_y = (double)(fin_derivate_y - ini_derivate_y) / CLOCKS_PER_SEC;
   printf("Tiempo segundo bloque serial: \t\t%.5g	segundos\n", secs_derivate_y);
   fin_derivate = clock();
   double secs_derivate = (double)(fin_derivate - ini_derivate) / CLOCKS_PER_SEC;
   printf("Tiempo total funcion: \t\t\t%.5g	segundos\n", secs_derivate);
   printf("========================================================\n");

}
