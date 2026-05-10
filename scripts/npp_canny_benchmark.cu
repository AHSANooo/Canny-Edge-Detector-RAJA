#include <cuda_runtime.h>
#include <nppi.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

struct PgmImage
{
    int rows = 0;
    int cols = 0;
    int maxval = 0;
    std::vector<unsigned char> pixels;
};

static bool read_token(FILE *fp, std::string &token)
{
    token.clear();

    int ch = 0;
    do {
        ch = fgetc(fp);
        if(ch == '#') {
            while(ch != '\n' && ch != EOF) {
                ch = fgetc(fp);
            }
        }
    } while(ch != EOF && (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f' || ch == '\v' || ch == '#'));

    if(ch == EOF) {
        return false;
    }

    token.push_back(static_cast<char>(ch));
    while(true) {
        ch = fgetc(fp);
        if(ch == EOF || ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f' || ch == '\v') {
            break;
        }
        if(ch == '#') {
            while(ch != '\n' && ch != EOF) {
                ch = fgetc(fp);
            }
            break;
        }
        token.push_back(static_cast<char>(ch));
    }

    return true;
}

static bool read_pgm(const char *path, PgmImage &image)
{
    FILE *fp = fopen(path, "rb");
    if(fp == nullptr) {
        std::fprintf(stderr, "Error opening %s\n", path);
        return false;
    }

    std::string token;
    if(!read_token(fp, token) || token != "P5") {
        std::fprintf(stderr, "Input file must be a binary PGM (P5): %s\n", path);
        fclose(fp);
        return false;
    }

    if(!read_token(fp, token)) {
        std::fprintf(stderr, "Missing PGM width.\n");
        fclose(fp);
        return false;
    }
    image.cols = std::atoi(token.c_str());

    if(!read_token(fp, token)) {
        std::fprintf(stderr, "Missing PGM height.\n");
        fclose(fp);
        return false;
    }
    image.rows = std::atoi(token.c_str());

    if(!read_token(fp, token)) {
        std::fprintf(stderr, "Missing PGM max value.\n");
        fclose(fp);
        return false;
    }
    image.maxval = std::atoi(token.c_str());

    if(image.rows <= 0 || image.cols <= 0 || image.maxval <= 0 || image.maxval > 255) {
        std::fprintf(stderr, "Unsupported PGM dimensions or max value.\n");
        fclose(fp);
        return false;
    }

    const size_t pixel_count = static_cast<size_t>(image.rows) * static_cast<size_t>(image.cols);
    image.pixels.resize(pixel_count);

    if(fread(image.pixels.data(), 1, pixel_count, fp) != pixel_count) {
        std::fprintf(stderr, "Error reading PGM pixel data.\n");
        fclose(fp);
        return false;
    }

    fclose(fp);
    return true;
}

static bool write_pgm(const char *path, const std::vector<unsigned char> &pixels, int rows, int cols)
{
    FILE *fp = fopen(path, "wb");
    if(fp == nullptr) {
        return false;
    }

    std::fprintf(fp, "P5\n%d %d\n255\n", cols, rows);
    const size_t pixel_count = static_cast<size_t>(rows) * static_cast<size_t>(cols);
    const size_t written = fwrite(pixels.data(), 1, pixel_count, fp);
    fclose(fp);
    return written == pixel_count;
}

static void check_cuda(cudaError_t status, const char *what)
{
    if(status != cudaSuccess) {
        std::fprintf(stderr, "%s: %s\n", what, cudaGetErrorString(status));
        std::exit(1);
    }
}

static void check_npp(NppStatus status, const char *what)
{
    if(status != NPP_SUCCESS) {
        std::fprintf(stderr, "%s failed with NPP status %d\n", what, static_cast<int>(status));
        std::exit(1);
    }
}

int main(int argc, char **argv)
{
    if(argc < 4) {
        std::fprintf(stderr, "Usage: %s input.pgm low_threshold high_threshold [runs]\n", argv[0]);
        return 1;
    }

    const char *input_path = argv[1];
    const int low_threshold = std::atoi(argv[2]);
    const int high_threshold = std::atoi(argv[3]);
    const int runs = (argc >= 5) ? std::atoi(argv[4]) : 10;

    if(runs <= 0 || low_threshold < 0 || high_threshold < low_threshold || high_threshold > 255) {
        std::fprintf(stderr, "Invalid thresholds or run count.\n");
        return 1;
    }

    PgmImage image;
    if(!read_pgm(input_path, image)) {
        return 1;
    }

    const size_t pixel_count = static_cast<size_t>(image.rows) * static_cast<size_t>(image.cols);
    const size_t image_bytes = pixel_count * sizeof(unsigned char);

    unsigned char *device_src = nullptr;
    unsigned char *device_dst = nullptr;
    unsigned char *device_buffer = nullptr;

    check_cuda(cudaMalloc(&device_src, image_bytes), "cudaMalloc(device_src)");
    check_cuda(cudaMalloc(&device_dst, image_bytes), "cudaMalloc(device_dst)");

    int buffer_size = 0;
    const NppiSize roi{image.cols, image.rows};
    const NppiPoint offset{0, 0};

    check_npp(nppiFilterCannyBorderGetBufferSize(roi, &buffer_size), "nppiFilterCannyBorderGetBufferSize");
    check_cuda(cudaMalloc(&device_buffer, static_cast<size_t>(buffer_size)), "cudaMalloc(device_buffer)");
    check_cuda(cudaMemcpy(device_src, image.pixels.data(), image_bytes, cudaMemcpyHostToDevice), "cudaMemcpy H2D");

    check_npp(
        nppiFilterCannyBorder_8u_C1R(
            device_src,
            image.cols,
            roi,
            offset,
            device_dst,
            image.cols,
            roi,
            NPP_FILTER_SOBEL,
            NPP_MASK_SIZE_3_X_3,
            static_cast<Npp16s>(low_threshold),
            static_cast<Npp16s>(high_threshold),
            nppiNormL2,
            NPP_BORDER_REPLICATE,
            device_buffer),
        "nppiFilterCannyBorder_8u_C1R warmup");
    check_cuda(cudaDeviceSynchronize(), "cudaDeviceSynchronize warmup");

    cudaEvent_t start_event = nullptr;
    cudaEvent_t stop_event = nullptr;
    check_cuda(cudaEventCreate(&start_event), "cudaEventCreate(start)");
    check_cuda(cudaEventCreate(&stop_event), "cudaEventCreate(stop)");

    float total_ms = 0.0f;
    for(int run = 0; run < runs; ++run) {
        check_cuda(cudaEventRecord(start_event), "cudaEventRecord(start)");
        check_npp(
            nppiFilterCannyBorder_8u_C1R(
                device_src,
                image.cols,
                roi,
                offset,
                device_dst,
                image.cols,
                roi,
                NPP_FILTER_SOBEL,
                NPP_MASK_SIZE_3_X_3,
                static_cast<Npp16s>(low_threshold),
                static_cast<Npp16s>(high_threshold),
                nppiNormL2,
                NPP_BORDER_REPLICATE,
                device_buffer),
            "nppiFilterCannyBorder_8u_C1R");
        check_cuda(cudaEventRecord(stop_event), "cudaEventRecord(stop)");
        check_cuda(cudaEventSynchronize(stop_event), "cudaEventSynchronize(stop)");

        float elapsed_ms = 0.0f;
        check_cuda(cudaEventElapsedTime(&elapsed_ms, start_event, stop_event), "cudaEventElapsedTime");
        total_ms += elapsed_ms;
    }

    std::vector<unsigned char> output(pixel_count);
    check_cuda(cudaMemcpy(output.data(), device_dst, image_bytes, cudaMemcpyDeviceToHost), "cudaMemcpy D2H");
    if(!write_pgm("npp_imagen_serial.pgm", output, image.rows, image.cols)) {
        std::fprintf(stderr, "Error writing npp_imagen_serial.pgm\n");
        return 1;
    }

    const double average_ms = total_ms / static_cast<double>(runs);
    std::printf("NPP average_ms=%.6f runs=%d input=%s low=%d high=%d\n", average_ms, runs, input_path, low_threshold, high_threshold);

    check_cuda(cudaEventDestroy(start_event), "cudaEventDestroy(start)");
    check_cuda(cudaEventDestroy(stop_event), "cudaEventDestroy(stop)");
    check_cuda(cudaFree(device_buffer), "cudaFree(device_buffer)");
    check_cuda(cudaFree(device_src), "cudaFree(device_src)");
    check_cuda(cudaFree(device_dst), "cudaFree(device_dst)");
    return 0;
}