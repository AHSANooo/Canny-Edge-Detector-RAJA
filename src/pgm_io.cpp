#include "pgm_io.hpp"

static int read_non_comment_line(FILE *fp, char *buf, int size)
{
   do{
      if(fgets(buf, size, fp) == NULL) return 0;
   }while(buf[0] == '#');
   return 1;
}

/******************************************************************************
* Function: read_pgm_image
* Purpose: This function reads in an image in PGM format. The image can be
* read in from either a file or from standard input. The image is only read
* from standard input when infilename = NULL. Because the PGM format includes
* the number of columns and the number of rows in the image, these are read
* from the file. Memory to store the image is allocated in this function.
* All comments in the header are discarded in the process of reading the
* image. Upon failure, this function returns 0, upon sucess it returns 1.
******************************************************************************/
int read_pgm_image(const char *infilename, chai::ManagedArray<unsigned char>& image, int *rows,
    int *cols)
{
   FILE *fp;
   char buf[71];
   int maxval;

   /***************************************************************************
   * Open the input image file for reading if a filename was given. If no
   * filename was provided, set fp to read from standard input.
   ***************************************************************************/
   if(infilename == NULL) fp = stdin;
   else{
      if((fp = fopen(infilename, "rb")) == NULL){
         fprintf(stderr, "Error reading the file %s in read_pgm_image().\n",
            infilename);
         return(0);
      }
   }

   /***************************************************************************
   * Verify that the image is in PGM format, read in the number of columns
   * and rows in the image and scan past all of the header information.
   ***************************************************************************/
   if(fgets(buf, 70, fp) == NULL){
      fprintf(stderr, "Error reading the PGM magic number.\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if(strncmp(buf,"P5",2) != 0){
      fprintf(stderr, "The file %s is not in PGM format in ", infilename);
      fprintf(stderr, "read_pgm_image().\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if(!read_non_comment_line(fp, buf, 70) || sscanf(buf, "%d %d", cols, rows) != 2){
      fprintf(stderr, "Error reading the PGM dimensions.\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if(!read_non_comment_line(fp, buf, 70) || sscanf(buf, "%d", &maxval) != 1){
      fprintf(stderr, "Error reading the PGM max value.\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if((*rows) <= 0 || (*cols) <= 0 || maxval <= 0 || maxval > 255){
      fprintf(stderr, "Unsupported PGM dimensions or max value in read_pgm_image().\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }

   /***************************************************************************
   * Allocate memory to store the image then read the image from the file.
   ***************************************************************************/
   image = canny_port::make_work_array<unsigned char>((*rows)*(*cols));

   if(static_cast<size_t>(*rows) != fread(image.data(chai::ExecutionSpace::CPU), (*cols), (*rows), fp)){
      fprintf(stderr, "Error reading the image data in read_pgm_image().\n");
      if(fp != stdin) fclose(fp);
      image.free();
      return(0);
   }
   
#if defined(CHAI_ENABLE_CUDA) || defined(CHAI_ENABLE_HIP)
   image.registerTouch(chai::ExecutionSpace::CPU);
#endif

   if(fp != stdin) fclose(fp);
   return(1);
}

/******************************************************************************
* Function: write_pgm_image
* Purpose: This function writes an image in PGM format. The file is either
* written to the file specified by outfilename or to standard output if
* outfilename = NULL. A comment can be written to the header if coment != NULL.
******************************************************************************/
int write_pgm_image(const char *outfilename, const chai::ManagedArray<unsigned char>& image, int rows,
    int cols, const char *comment, int maxval)
{
   FILE *fp;

   /***************************************************************************
   * Open the output image file for writing if a filename was given. If no
   * filename was provided, set fp to write to standard output.
   ***************************************************************************/
   if(outfilename == NULL) fp = stdout;
   else{
      if((fp = fopen(outfilename, "wb")) == NULL){
         fprintf(stderr, "Error writing the file %s in write_pgm_image().\n",
            outfilename);
         return(0);
      }
   }

   /***************************************************************************
   * Write the header information to the PGM file.
   ***************************************************************************/
   fprintf(fp, "P5\n%d %d\n", cols, rows);
   if(comment != NULL)
      if(strlen(comment) <= 70) fprintf(fp, "# %s\n", comment);
   fprintf(fp, "%d\n", maxval);

   /***************************************************************************
   * Write the image data to the file.
   ***************************************************************************/
   if(static_cast<size_t>(rows) != fwrite(image.data(chai::ExecutionSpace::CPU), cols, rows, fp)){
      fprintf(stderr, "Error writing the image data in write_pgm_image().\n");
      if(fp != stdout) fclose(fp);
      return(0);
   }

   if(fp != stdout) fclose(fp);
   return(1);
}

/******************************************************************************
* Function: read_ppm_image
* Purpose: This function reads in an image in PPM format. The image can be
* read in from either a file or from standard input. The image is only read
* from standard input when infilename = NULL. Because the PPM format includes
* the number of columns and the number of rows in the image, these are read
* from the file. Memory to store the image is allocated in this function.
* All comments in the header are discarded in the process of reading the
* image. Upon failure, this function returns 0, upon sucess it returns 1.
******************************************************************************/
int read_ppm_image(const char *infilename, chai::ManagedArray<unsigned char>& image_red,
    chai::ManagedArray<unsigned char>& image_grn, chai::ManagedArray<unsigned char>& image_blu, int *rows,
    int *cols)
{
   FILE *fp;
   char buf[71];
   int p, size, maxval;

   /***************************************************************************
   * Open the input image file for reading if a filename was given. If no
   * filename was provided, set fp to read from standard input.
   ***************************************************************************/
   if(infilename == NULL) fp = stdin;
   else{
      if((fp = fopen(infilename, "rb")) == NULL){
         fprintf(stderr, "Error reading the file %s in read_ppm_image().\n",
            infilename);
         return(0);
      }
   }

   /***************************************************************************
   * Verify that the image is in PPM format, read in the number of columns
   * and rows in the image and scan past all of the header information.
   ***************************************************************************/
   if(fgets(buf, 70, fp) == NULL){
      fprintf(stderr, "Error reading the PPM magic number.\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if(strncmp(buf,"P6",2) != 0){
      fprintf(stderr, "The file %s is not in PPM format in ", infilename);
      fprintf(stderr, "read_ppm_image().\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if(!read_non_comment_line(fp, buf, 70) || sscanf(buf, "%d %d", cols, rows) != 2){
      fprintf(stderr, "Error reading the PPM dimensions.\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if(!read_non_comment_line(fp, buf, 70) || sscanf(buf, "%d", &maxval) != 1){
      fprintf(stderr, "Error reading the PPM max value.\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }
   if((*rows) <= 0 || (*cols) <= 0 || maxval <= 0 || maxval > 255){
      fprintf(stderr, "Unsupported PPM dimensions or max value in read_ppm_image().\n");
      if(fp != stdin) fclose(fp);
      return(0);
   }

   /***************************************************************************
   * Allocate memory to store the image then read the image from the file.
   ***************************************************************************/
   image_red = canny_port::make_host_array<unsigned char>((*rows)*(*cols));
   image_grn = canny_port::make_host_array<unsigned char>((*rows)*(*cols));
   image_blu = canny_port::make_host_array<unsigned char>((*rows)*(*cols));

   size = (*rows)*(*cols);
   for(p=0;p<size;p++){
      image_red[p] = (unsigned char)fgetc(fp);
      image_grn[p] = (unsigned char)fgetc(fp);
      image_blu[p] = (unsigned char)fgetc(fp);
   }

   if(fp != stdin) fclose(fp);
   return(1);
}

/******************************************************************************
* Function: write_ppm_image
* Purpose: This function writes an image in PPM format. The file is either
* written to the file specified by outfilename or to standard output if
* outfilename = NULL. A comment can be written to the header if coment != NULL.
******************************************************************************/
int write_ppm_image(const char *outfilename, const chai::ManagedArray<unsigned char>& image_red,
    const chai::ManagedArray<unsigned char>& image_grn, const chai::ManagedArray<unsigned char>& image_blu, int rows,
    int cols, const char *comment, int maxval)
{
   FILE *fp;
   long size, p;

   /***************************************************************************
   * Open the output image file for writing if a filename was given. If no
   * filename was provided, set fp to write to standard output.
   ***************************************************************************/
   if(outfilename == NULL) fp = stdout;
   else{
      if((fp = fopen(outfilename, "wb")) == NULL){
         fprintf(stderr, "Error writing the file %s in write_pgm_image().\n",
            outfilename);
         return(0);
      }
   }

   /***************************************************************************
   * Write the header information to the PGM file.
   ***************************************************************************/
   fprintf(fp, "P6\n%d %d\n", cols, rows);
   if(comment != NULL)
      if(strlen(comment) <= 70) fprintf(fp, "# %s\n", comment);
   fprintf(fp, "%d\n", maxval);

   /***************************************************************************
   * Write the image data to the file.
   ***************************************************************************/
   size = (long)rows * (long)cols;
   for(p=0;p<size;p++){      /* Write the image in pixel interleaved format. */
      fputc(image_red[p], fp);
      fputc(image_grn[p], fp);
      fputc(image_blu[p], fp);
   }

   if(fp != stdout) fclose(fp);
   return(1);
}
//<------------------------- end pgm_io.c ------------------------->
