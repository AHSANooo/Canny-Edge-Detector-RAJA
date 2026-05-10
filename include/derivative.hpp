#ifndef DERIVATIVE_HPP
#define DERIVATIVE_HPP
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "canny_portability.hpp"

void derrivative_x_y(const chai::ManagedArray<short int>& smoothedim, int rows, int cols, chai::ManagedArray<short int>& delta_x, chai::ManagedArray<short int>& delta_y);
void magnitude_x_y(const chai::ManagedArray<short int>& delta_x, const chai::ManagedArray<short int>& delta_y, int rows, int cols, chai::ManagedArray<short int>& magnitude);
void radian_direction(const chai::ManagedArray<short int>& delta_x, const chai::ManagedArray<short int>& delta_y, int rows, int cols, chai::ManagedArray<float>& dir_radians, int xdirtag, int ydirtag);
double angle_radians(double x, double y);
#endif
