#ifndef NMS_HPP
#define NMS_HPP
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "canny_portability.hpp"

void non_max_supp(const chai::ManagedArray<short>& mag, const chai::ManagedArray<short>& gradx, const chai::ManagedArray<short>& grady, int nrows, int ncols, chai::ManagedArray<unsigned char>& result);
#endif
