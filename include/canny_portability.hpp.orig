#ifndef CANNY_PORTABILITY_HPP
#define CANNY_PORTABILITY_HPP

#include "RAJA/RAJA.hpp"
#include "chai/ManagedArray.hpp"
#include "umpire/ResourceManager.hpp"
#include "umpire/strategy/QuickPool.hpp"

#include <cstddef>
#include <initializer_list>
#include <utility>

#if defined(RAJA_ENABLE_CUDA)
#define CANNY_LAMBDA [=] __host__ __device__
#elif defined(RAJA_LAMBDA)
#define CANNY_LAMBDA RAJA_LAMBDA
#else
#define CANNY_LAMBDA [=]
#endif

namespace canny_port {

constexpr int tile_size = 32;

#if defined(RAJA_ENABLE_CUDA)
constexpr int cuda_block_size = 256;
using exec_policy = RAJA::cuda_exec<cuda_block_size>;
using tile_exec_policy = exec_policy;
#elif defined(RAJA_ENABLE_OPENMP)
using exec_policy = RAJA::omp_parallel_for_exec;
using tile_exec_policy = RAJA::omp_parallel_for_exec;
#else
using exec_policy = RAJA::seq_exec;
using tile_exec_policy = RAJA::seq_exec;
#endif

using tiled_2d_kernel_policy = RAJA::KernelPolicy<
   RAJA::statement::Tile<1, RAJA::tile_fixed<tile_size>, tile_exec_policy,
      RAJA::statement::Tile<0, RAJA::tile_fixed<tile_size>, RAJA::seq_exec,
         RAJA::statement::For<1, RAJA::seq_exec,
            RAJA::statement::For<0, RAJA::seq_exec,
               RAJA::statement::Lambda<0>
            >
         >
      >
   >
>;

inline RAJA::RangeSegment range(int begin, int end)
{
   return RAJA::RangeSegment(begin, end);
}

inline umpire::Allocator host_pool()
{
   static umpire::Allocator pool = [] {
      auto& rm = umpire::ResourceManager::getInstance();
      return rm.makeAllocator<umpire::strategy::QuickPool>(
         "canny_host_pool", rm.getAllocator("HOST"));
   }();
   return pool;
}

#if defined(CHAI_ENABLE_CUDA) || defined(CHAI_ENABLE_HIP)
inline umpire::Allocator device_pool()
{
   static umpire::Allocator pool = [] {
      auto& rm = umpire::ResourceManager::getInstance();
      return rm.makeAllocator<umpire::strategy::QuickPool>(
         "canny_device_pool", rm.getAllocator("DEVICE"));
   }();
   return pool;
}
#endif

template <typename T>
chai::ManagedArray<T> make_host_array(std::size_t size)
{
   return chai::ManagedArray<T>(
      size,
      std::initializer_list<chai::ExecutionSpace>{chai::CPU},
      std::initializer_list<umpire::Allocator>{host_pool()},
      chai::CPU);
}

template <typename T>
chai::ManagedArray<T> make_work_array(std::size_t size)
{
#if defined(CHAI_ENABLE_CUDA) || defined(CHAI_ENABLE_HIP)
   return chai::ManagedArray<T>(
      size,
      std::initializer_list<chai::ExecutionSpace>{chai::CPU, chai::GPU},
      std::initializer_list<umpire::Allocator>{host_pool(), device_pool()},
      chai::CPU);
#else
   return make_host_array<T>(size);
#endif
}

template <typename Body>
void forall(int begin, int end, Body&& body)
{
   RAJA::forall<exec_policy>(range(begin, end), body);
}

template <typename Body>
void kernel_2d(int rows, int cols, Body&& body)
{
#if defined(RAJA_ENABLE_CUDA)
   const int total = rows * cols;
   auto body_copy = std::forward<Body>(body);
   RAJA::forall<exec_policy>(range(0, total), CANNY_LAMBDA(int idx) {
      const int r = idx / cols;
      const int c = idx % cols;
      body_copy(c, r);
   });
#else
   RAJA::kernel<tiled_2d_kernel_policy>(
      RAJA::make_tuple(RAJA::TypedRangeSegment<int>(0, cols),
                       RAJA::TypedRangeSegment<int>(0, rows)),
      body);
#endif
}

} // namespace canny_port

#endif
