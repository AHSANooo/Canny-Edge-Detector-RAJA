#ifndef GAUSSIAN_HPP
#define GAUSSIAN_HPP
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "canny_portability.hpp"

void gaussian_smooth(const chai::ManagedArray<unsigned char>& image, int rows, int cols, float sigma, chai::ManagedArray<short int>& smoothedim);
void make_gaussian_kernel(float sigma, chai::ManagedArray<float>& kernel, int *windowsize);
#endif
