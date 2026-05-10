#ifndef PGM_IO_HPP
#define PGM_IO_HPP
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "canny_portability.hpp"

int read_pgm_image(const char *infilename, chai::ManagedArray<unsigned char>& image, int *rows, int *cols);
int write_pgm_image(const char *outfilename, const chai::ManagedArray<unsigned char>& image, int rows, int cols, const char *comment, int maxval);
int read_ppm_image(const char *infilename, chai::ManagedArray<unsigned char>& image_red, chai::ManagedArray<unsigned char>& image_grn, chai::ManagedArray<unsigned char>& image_blu, int *rows, int *cols);
int write_ppm_image(const char *outfilename, const chai::ManagedArray<unsigned char>& image_red, const chai::ManagedArray<unsigned char>& image_grn, const chai::ManagedArray<unsigned char>& image_blu, int rows, int cols, const char *comment, int maxval);
#endif
