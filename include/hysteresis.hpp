#ifndef HYSTERESIS_HPP
#define HYSTERESIS_HPP
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "canny_portability.hpp"

void apply_hysteresis(const chai::ManagedArray<short int>& mag, const chai::ManagedArray<unsigned char>& nms, int rows, int cols, float tlow, float thigh, chai::ManagedArray<unsigned char>& edge);
#endif
