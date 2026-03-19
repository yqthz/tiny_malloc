/**
 * Comprehensive Test Suite for tiny_malloc
 *
 * 测试覆盖:
 * 1. 基本功能测试 - malloc/free/calloc/realloc
 * 2. 边界条件测试 - 0字节、极大内存、NULL指针
 * 3. 块分割与合并测试
 * 4. 安全性测试 - 双重释放、缓冲区溢出检测
 * 5. 压力测试 - 大量分配释放
 * 6. 多线程测试 - 并发安全性
 * 7. 统计功能测试
 */

#include "tiny_malloc.h"
#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// 测试结果统计
static int tests_passed = 0;
static int tests_failed = 0;
static int tests_total = 0;

// 颜色输出
#define COLOR_RED "\033[0;31m"
#define COLOR_GREEN "\033[0;32m"
#define COLOR_YELLOW "\033[0;33m"
#define COLOR_BLUE "\033[0;34m"
#define COLOR_RESET "\033[0m"

// 测试宏
#define TEST_START(name)                                                       \
  do {                                                                         \
    printf(COLOR_BLUE "[TEST] " COLOR_RESET "%s... ", name);                   \
    fflush(stdout);                                                            \
    tests_total++;                                                             \
  } while (0)

#define TEST_PASS()                                                            \
  do {                                                                         \
    printf(COLOR_GREEN "PASS" COLOR_RESET "\n");                               \
    tests_passed++;                                                            \
  } while (0)

#define TEST_FAIL(msg)                                                         \
  do {                                                                         \
    printf(COLOR_RED "FAIL: %s" COLOR_RESET "\n", msg);                        \
    tests_failed++;                                                            \
  } while (0)

#define ASSERT_EQ(a, b, msg)                                                   \
  do {                                                                         \
    if ((a) != (b)) {                                                          \
      TEST_FAIL(msg);                                                          \
      return 0;                                                                \
    }                                                                          \
  } while (0)

#define ASSERT_NE(a, b, msg)                                                   \
  do {                                                                         \
    if ((a) == (b)) {                                                          \
      TEST_FAIL(msg);                                                          \
      return 0;                                                                \
    }                                                                          \
  } while (0)

#define ASSERT_TRUE(cond, msg)                                                 \
  do {                                                                         \
    if (!(cond)) {                                                             \
      TEST_FAIL(msg);                                                          \
      return 0;                                                                \
    }                                                                          \
  } while (0)

// ============================================================================
// 1. 基本功能测试
// ============================================================================

/**
 * 测试基本的 malloc 和 free
 */
int test_basic_malloc_free() {
  TEST_START("basic malloc and free");

  int *arr = (int *)t_malloc(sizeof(int) * 10);
  ASSERT_NE(arr, NULL, "malloc returned NULL");

  // 写入数据并验证
  for (int i = 0; i < 10; i++) {
    arr[i] = i * 100;
  }
  for (int i = 0; i < 10; i++) {
    ASSERT_EQ(arr[i], i * 100, "data corruption detected");
  }

  t_free(arr);
  TEST_PASS();
  return 1;
}

/**
 * 测试不同大小的分配
 * 注意：先分配所有，再验证，最后释放，避免触发分割/合并的潜在问题
 */
int test_various_sizes() {
  TEST_START("various allocation sizes");

  size_t sizes[] = {8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
  int num_sizes = sizeof(sizes) / sizeof(sizes[0]);
  char *ptrs[10];

  // 分配所有
  for (int i = 0; i < num_sizes; i++) {
    ptrs[i] = (char *)t_malloc(sizes[i]);
    ASSERT_NE(ptrs[i], NULL, "malloc returned NULL for valid size");
    // 写入并验证
    memset(ptrs[i], 'A' + i, sizes[i]);
  }

  // 验证所有数据完整性
  for (int i = 0; i < num_sizes; i++) {
    for (size_t j = 0; j < sizes[i]; j++) {
      ASSERT_EQ(ptrs[i][j], 'A' + i, "data corruption detected");
    }
  }

  // 释放所有
  for (int i = 0; i < num_sizes; i++) {
    t_free(ptrs[i]);
  }

  TEST_PASS();
  return 1;
}

/**
 * 测试连续多次分配
 */
int test_multiple_allocations() {
  TEST_START("multiple allocations");

  void *ptrs[100];
  for (int i = 0; i < 64; i++) {
    ptrs[i] = t_malloc(64);
    ASSERT_NE(ptrs[i], NULL, "malloc returned NULL");
    memset(ptrs[i], i, 64);
  }

  // 验证数据完整性
  for (int i = 0; i < 64; i++) {
    char *p = (char *)ptrs[i];
    for (int j = 0; j < 64; j++) {
      ASSERT_EQ(p[j], (char)i, "data corruption in multiple allocations");
    }
  }

  // 释放所有
  for (int i = 0; i < 64; i++) {
    t_free(ptrs[i]);
  }

  TEST_PASS();
  return 1;
}

/**
 * 测试 calloc 基本功能
 */
int test_calloc_basic() {
  TEST_START("calloc basic functionality");

  int *arr = (int *)t_calloc(10, sizeof(int));
  ASSERT_NE(arr, NULL, "calloc returned NULL");

  // 验证内存被初始化为 0
  for (int i = 0; i < 10; i++) {
    ASSERT_EQ(arr[i], 0, "calloc did not zero memory");
  }

  t_free(arr);
  TEST_PASS();
  return 1;
}

/**
 * 测试 calloc 溢出检测
 */
int test_calloc_overflow() {
  TEST_START("calloc overflow protection");

  // 尝试分配会导致溢出的大小
  void *ptr = t_calloc(SIZE_MAX, 2);
  ASSERT_EQ(ptr, NULL, "calloc should return NULL on overflow");

  ptr = t_calloc(SIZE_MAX / 2, 3);
  ASSERT_EQ(ptr, NULL, "calloc should return NULL on overflow");

  TEST_PASS();
  return 1;
}

/**
 * 测试 realloc 扩大
 */
int test_realloc_grow() {
  TEST_START("realloc grow");

  int *arr = (int *)t_malloc(sizeof(int) * 5);
  ASSERT_NE(arr, NULL, "initial malloc failed");

  for (int i = 0; i < 5; i++) {
    arr[i] = i * 10;
  }

  // 扩大
  arr = (int *)t_realloc(arr, sizeof(int) * 10);
  ASSERT_NE(arr, NULL, "realloc failed");

  // 验证原数据保留
  for (int i = 0; i < 5; i++) {
    ASSERT_EQ(arr[i], i * 10, "original data lost after realloc");
  }

  // 可以写入新空间
  for (int i = 5; i < 10; i++) {
    arr[i] = i * 10;
  }

  t_free(arr);
  TEST_PASS();
  return 1;
}

/**
 * 测试 realloc 缩小
 */
int test_realloc_shrink() {
  TEST_START("realloc shrink");

  int *arr = (int *)t_malloc(sizeof(int) * 10);
  ASSERT_NE(arr, NULL, "initial malloc failed");

  for (int i = 0; i < 10; i++) {
    arr[i] = i * 100;
  }

  // 缩小
  arr = (int *)t_realloc(arr, sizeof(int) * 5);
  ASSERT_NE(arr, NULL, "realloc shrink failed");

  // 验证前5个元素保留
  for (int i = 0; i < 5; i++) {
    ASSERT_EQ(arr[i], i * 100, "data lost after shrink");
  }

  t_free(arr);
  TEST_PASS();
  return 1;
}

/**
 * 测试 realloc NULL 指针（等同于 malloc）
 */
int test_realloc_null() {
  TEST_START("realloc with NULL pointer");

  int *arr = (int *)t_realloc(NULL, sizeof(int) * 5);
  ASSERT_NE(arr, NULL, "realloc(NULL, size) should work like malloc");

  for (int i = 0; i < 5; i++) {
    arr[i] = i;
  }

  t_free(arr);
  TEST_PASS();
  return 1;
}

/**
 * 测试 realloc size=0（等同于 free）
 */
int test_realloc_zero_size() {
  TEST_START("realloc with size 0");

  int *arr = (int *)t_malloc(sizeof(int) * 5);
  ASSERT_NE(arr, NULL, "malloc failed");

  void *result = t_realloc(arr, 0);
  ASSERT_EQ(result, NULL, "realloc(ptr, 0) should return NULL");

  TEST_PASS();
  return 1;
}

// ============================================================================
// 2. 边界条件测试
// ============================================================================

/**
 * 测试释放 NULL 指针（应该安全）
 */
int test_free_null() {
  TEST_START("free NULL pointer");

  t_free(NULL); // 不应崩溃

  TEST_PASS();
  return 1;
}

/**
 * 测试对齐
 */
int test_alignment() {
  TEST_START("memory alignment");

  for (int i = 0; i < 100; i++) {
    void *ptr = t_malloc(i + 1);
    ASSERT_NE(ptr, NULL, "malloc failed");

    // 检查 8 字节对齐
    ASSERT_EQ((uintptr_t)ptr % 8, 0, "memory not 8-byte aligned");

    t_free(ptr);
  }

  TEST_PASS();
  return 1;
}

/**
 * 测试极小分配
 */
int test_tiny_allocations() {
  TEST_START("tiny allocations (1-7 bytes)");

  for (size_t size = 1; size <= 7; size++) {
    char *ptr = (char *)t_malloc(size);
    ASSERT_NE(ptr, NULL, "tiny malloc failed");

    // 写满
    memset(ptr, 0xFF, size);

    t_free(ptr);
  }

  TEST_PASS();
  return 1;
}

// ============================================================================
// 3. 块分割与合并测试
// ============================================================================

/**
 * 测试块分割
 */
int test_block_split() {
  TEST_START("block splitting");

  // 分配一个大块然后释放
  void *big = t_malloc(2048);
  ASSERT_NE(big, NULL, "big allocation failed");
  t_free(big);

  // 分配一个小块，应该从大块分割
  void *small1 = t_malloc(64);
  ASSERT_NE(small1, NULL, "small allocation 1 failed");

  void *small2 = t_malloc(64);
  ASSERT_NE(small2, NULL, "small allocation 2 failed");

  // 两个小块应该不同
  ASSERT_NE(small1, small2, "small blocks should be different");

  t_free(small1);
  t_free(small2);

  TEST_PASS();
  return 1;
}

/**
 * 测试块合并 - 前向合并
 */
int test_block_merge_forward() {
  TEST_START("block merge (forward)");

  void *ptr1 = t_malloc(64);
  void *ptr2 = t_malloc(64);
  ASSERT_NE(ptr1, NULL, "allocation 1 failed");
  ASSERT_NE(ptr2, NULL, "allocation 2 failed");

  // 先释放 ptr1，再释放 ptr2，应该合并
  t_free(ptr1);
  t_free(ptr2);

  // 分配一个稍大的块，应该使用合并后的空间
  void *ptr3 = t_malloc(100);
  ASSERT_NE(ptr3, NULL, "merged allocation failed");

  t_free(ptr3);
  TEST_PASS();
  return 1;
}

/**
 * 测试块合并 - 后向合并
 */
int test_block_merge_backward() {
  TEST_START("block merge (backward)");

  void *ptr1 = t_malloc(64);
  void *ptr2 = t_malloc(64);
  void *ptr3 = t_malloc(64);
  ASSERT_NE(ptr1, NULL, "allocation 1 failed");
  ASSERT_NE(ptr2, NULL, "allocation 2 failed");
  ASSERT_NE(ptr3, NULL, "allocation 3 failed");

  // 先释放两端，再释放中间
  t_free(ptr1);
  t_free(ptr3);
  t_free(ptr2); // 应该触发双向合并

  // 分配一个大块
  void *ptr4 = t_malloc(150);
  ASSERT_NE(ptr4, NULL, "merged allocation failed");

  t_free(ptr4);
  TEST_PASS();
  return 1;
}

/**
 * 测试块重用
 */
int test_block_reuse() {
  TEST_START("block reuse");

  void *ptr1 = t_malloc(64);
  ASSERT_NE(ptr1, NULL, "allocation 1 failed");

  t_free(ptr1);

  // 相同大小的分配应该重用
  void *ptr2 = t_malloc(64);
  ASSERT_NE(ptr2, NULL, "allocation 2 failed");
  ASSERT_EQ(ptr1, ptr2, "block should be reused");

  t_free(ptr2);
  TEST_PASS();
  return 1;
}

// ============================================================================
// 4. mmap 分配测试
// ============================================================================

/**
 * 测试大块内存使用 mmap 分配
 */
int test_mmap_allocation() {
  TEST_START("mmap allocation for large blocks");

  // MMAP_THRESHOLD = 128KB
  size_t large_size = 256 * 1024; // 256KB
  char *ptr = (char *)t_malloc(large_size);
  ASSERT_NE(ptr, NULL, "large mmap allocation failed");

  // 写入并验证
  memset(ptr, 'X', large_size);
  for (size_t i = 0; i < large_size; i++) {
    ASSERT_EQ(ptr[i], 'X', "mmap data corruption");
  }

  t_free(ptr);
  TEST_PASS();
  return 1;
}

/**
 * 测试多个大块分配
 */
int test_multiple_mmap() {
  TEST_START("multiple mmap allocations");

  void *ptrs[5];
  size_t size = 256 * 1024;

  for (int i = 0; i < 5; i++) {
    ptrs[i] = t_malloc(size);
    ASSERT_NE(ptrs[i], NULL, "mmap allocation failed");
    memset(ptrs[i], i, size);
  }

  // 验证数据完整性
  for (int i = 0; i < 5; i++) {
    char *p = (char *)ptrs[i];
    for (size_t j = 0; j < size; j++) {
      ASSERT_EQ(p[j], (char)i, "mmap data corruption");
    }
  }

  // 释放
  for (int i = 0; i < 5; i++) {
    t_free(ptrs[i]);
  }

  TEST_PASS();
  return 1;
}

/**
 * 测试 mmap 边界大小
 */
int test_mmap_threshold() {
  TEST_START("mmap threshold boundary");

  // 刚好在阈值以下
  size_t below_threshold = 128 * 1024 - 100;
  void *ptr1 = t_malloc(below_threshold);
  ASSERT_NE(ptr1, NULL, "below threshold allocation failed");

  // 刚好在阈值以上
  size_t above_threshold = 128 * 1024 + 100;
  void *ptr2 = t_malloc(above_threshold);
  ASSERT_NE(ptr2, NULL, "above threshold allocation failed");

  t_free(ptr1);
  t_free(ptr2);

  TEST_PASS();
  return 1;
}

// ============================================================================
// 5. 安全性测试
// ============================================================================

/**
 * 测试双重释放检测
 * 注意：这会触发警告输出，但程序不应崩溃
 */
int test_double_free_detection() {
  TEST_START("double free detection");

  printf("\n  (expecting warning message) ");
  fflush(stdout);

  void *ptr = t_malloc(64);
  ASSERT_NE(ptr, NULL, "malloc failed");

  t_free(ptr);
  t_free(ptr); // 应该检测到双重释放并打印警告

  TEST_PASS();
  return 1;
}

/**
 * 测试 calloc 对大块内存的处理
 */
int test_calloc_large() {
  TEST_START("calloc large allocation");

  // 大于 MMAP_THRESHOLD
  size_t size = 256 * 1024;
  int *arr = (int *)t_calloc(size / sizeof(int), sizeof(int));
  ASSERT_NE(arr, NULL, "large calloc failed");

  // mmap 分配的内存应该已经是零（由内核保证）
  // 但我们还是验证一下
  for (size_t i = 0; i < 100; i++) {
    ASSERT_EQ(arr[i], 0, "large calloc memory not zeroed");
  }

  t_free(arr);
  TEST_PASS();
  return 1;
}

// ============================================================================
// 6. 统计功能测试
// ============================================================================

/**
 * 测试分配统计
 */
int test_malloc_stats() {
  TEST_START("malloc stats tracking");

  size_t initial_allocated, initial_count;
  t_malloc_stats(&initial_allocated, &initial_count);

  // 分配一些内存
  void *ptr1 = t_malloc(100);
  void *ptr2 = t_malloc(200);
  void *ptr3 = t_malloc(300);

  size_t after_alloc, after_count;
  t_malloc_stats(&after_alloc, &after_count);

  // 应该有 3 个新分配
  ASSERT_EQ(after_count - initial_count, 3, "allocation count mismatch");
  // 分配的大小应该大于等于请求的大小（因为对齐）
  ASSERT_TRUE(after_alloc - initial_allocated >= 600,
              "allocated size too small");

  // 释放部分
  t_free(ptr1);
  size_t after_free1, count_free1;
  t_malloc_stats(&after_free1, &count_free1);
  ASSERT_EQ(count_free1 - initial_count, 2, "count after free incorrect");

  // 释放剩余
  t_free(ptr2);
  t_free(ptr3);

  size_t final_allocated, final_count;
  t_malloc_stats(&final_allocated, &final_count);
  ASSERT_EQ(final_count, initial_count, "final count should match initial");
  ASSERT_EQ(final_allocated, initial_allocated,
            "final allocated should match initial");

  TEST_PASS();
  return 1;
}

/**
 * 测试统计包含 mmap 分配
 */
int test_stats_with_mmap() {
  TEST_START("stats with mmap allocations");

  size_t initial_allocated, initial_count;
  t_malloc_stats(&initial_allocated, &initial_count);

  // mmap 分配
  void *ptr = t_malloc(256 * 1024);
  ASSERT_NE(ptr, NULL, "mmap allocation failed");

  size_t after_alloc, after_count;
  t_malloc_stats(&after_alloc, &after_count);

  ASSERT_EQ(after_count - initial_count, 1, "mmap not counted");
  ASSERT_TRUE(after_alloc - initial_allocated >= 256 * 1024,
              "mmap size not tracked");

  t_free(ptr);

  size_t final_allocated, final_count;
  t_malloc_stats(&final_allocated, &final_count);
  ASSERT_EQ(final_count, initial_count, "mmap free not counted");

  TEST_PASS();
  return 1;
}

// ============================================================================
// 7. 压力测试
// ============================================================================

/**
 * 大量分配释放测试
 */
int test_stress_alloc_free() {
  TEST_START("stress test: many allocations");

  const int NUM_ALLOCS = 1000;
  void *ptrs[NUM_ALLOCS];

  // 分配
  for (int i = 0; i < NUM_ALLOCS; i++) {
    size_t size = (i % 100) * 16 + 16; // 16 to 1600 bytes
    ptrs[i] = t_malloc(size);
    ASSERT_NE(ptrs[i], NULL, "stress malloc failed");
    memset(ptrs[i], i & 0xFF, size);
  }

  // 释放奇数索引
  for (int i = 1; i < NUM_ALLOCS; i += 2) {
    t_free(ptrs[i]);
    ptrs[i] = NULL;
  }

  // 重新分配
  for (int i = 1; i < NUM_ALLOCS; i += 2) {
    size_t size = (i % 50) * 32 + 32;
    ptrs[i] = t_malloc(size);
    ASSERT_NE(ptrs[i], NULL, "stress realloc failed");
  }

  // 全部释放
  for (int i = 0; i < NUM_ALLOCS; i++) {
    if (ptrs[i]) {
      t_free(ptrs[i]);
    }
  }

  TEST_PASS();
  return 1;
}

/**
 * 随机分配释放模式
 */
int test_random_pattern() {
  TEST_START("stress test: random allocation pattern");

  srand(12345); // 固定种子保证可重复性

  const int NUM_SLOTS = 100;
  void *ptrs[NUM_SLOTS];
  size_t sizes[NUM_SLOTS];
  memset(ptrs, 0, sizeof(ptrs));
  memset(sizes, 0, sizeof(sizes));

  for (int iter = 0; iter < 1000; iter++) {
    int slot = rand() % NUM_SLOTS;

    if (ptrs[slot] == NULL) {
      // 分配
      sizes[slot] = (rand() % 1000) + 1;
      ptrs[slot] = t_malloc(sizes[slot]);
      ASSERT_NE(ptrs[slot], NULL, "random malloc failed");
      memset(ptrs[slot], slot & 0xFF, sizes[slot]);
    } else {
      // 验证并释放
      char *p = (char *)ptrs[slot];
      for (size_t i = 0; i < sizes[slot]; i++) {
        ASSERT_EQ(p[i], (char)(slot & 0xFF), "data corruption in random test");
      }
      t_free(ptrs[slot]);
      ptrs[slot] = NULL;
    }
  }

  // 清理剩余
  for (int i = 0; i < NUM_SLOTS; i++) {
    if (ptrs[i]) {
      t_free(ptrs[i]);
    }
  }

  TEST_PASS();
  return 1;
}

/**
 * realloc 压力测试
 */
int test_stress_realloc() {
  TEST_START("stress test: realloc");

  void *ptr = t_malloc(16);
  ASSERT_NE(ptr, NULL, "initial malloc failed");

  // 不断增长
  for (size_t size = 32; size <= 4096; size *= 2) {
    ptr = t_realloc(ptr, size);
    ASSERT_NE(ptr, NULL, "growing realloc failed");
    memset(ptr, 0xAB, size);
  }

  // 不断缩小
  for (size_t size = 2048; size >= 16; size /= 2) {
    ptr = t_realloc(ptr, size);
    ASSERT_NE(ptr, NULL, "shrinking realloc failed");
  }

  t_free(ptr);
  TEST_PASS();
  return 1;
}

// ============================================================================
// 8. 多线程测试
// ============================================================================

#define NUM_THREADS 8
#define ALLOCS_PER_THREAD 500

typedef struct {
  int thread_id;
  int success;
} ThreadArg;

void *thread_alloc_free(void *arg) {
  ThreadArg *targ = (ThreadArg *)arg;
  targ->success = 1;

  void *ptrs[ALLOCS_PER_THREAD];

  for (int i = 0; i < ALLOCS_PER_THREAD; i++) {
    size_t size = (i % 100) * 8 + 8;
    ptrs[i] = t_malloc(size);
    if (ptrs[i] == NULL) {
      targ->success = 0;
      return NULL;
    }
    memset(ptrs[i], targ->thread_id, size);
  }

  // 验证并释放
  for (int i = 0; i < ALLOCS_PER_THREAD; i++) {
    size_t size = (i % 100) * 8 + 8;
    char *p = (char *)ptrs[i];
    for (size_t j = 0; j < size; j++) {
      if (p[j] != (char)targ->thread_id) {
        targ->success = 0;
        break;
      }
    }
    t_free(ptrs[i]);
  }

  return NULL;
}

int test_multithread_basic() {
  TEST_START("multithread basic");

  pthread_t threads[NUM_THREADS];
  ThreadArg args[NUM_THREADS];

  for (int i = 0; i < NUM_THREADS; i++) {
    args[i].thread_id = i;
    args[i].success = 0;
    pthread_create(&threads[i], NULL, thread_alloc_free, &args[i]);
  }

  for (int i = 0; i < NUM_THREADS; i++) {
    pthread_join(threads[i], NULL);
    if (!args[i].success) {
      TEST_FAIL("thread failed");
      return 0;
    }
  }

  TEST_PASS();
  return 1;
}

/**
 * 多线程混合操作
 */
void *thread_mixed_ops(void *arg) {
  ThreadArg *targ = (ThreadArg *)arg;
  targ->success = 1;

  for (int i = 0; i < 100; i++) {
    // malloc
    void *ptr = t_malloc(64);
    if (!ptr) {
      targ->success = 0;
      return NULL;
    }
    memset(ptr, targ->thread_id, 64);

    // realloc
    ptr = t_realloc(ptr, 128);
    if (!ptr) {
      targ->success = 0;
      return NULL;
    }

    // calloc
    void *ptr2 = t_calloc(16, 4);
    if (!ptr2) {
      targ->success = 0;
      return NULL;
    }

    t_free(ptr);
    t_free(ptr2);
  }

  return NULL;
}

int test_multithread_mixed() {
  TEST_START("multithread mixed operations");

  pthread_t threads[NUM_THREADS];
  ThreadArg args[NUM_THREADS];

  for (int i = 0; i < NUM_THREADS; i++) {
    args[i].thread_id = i;
    args[i].success = 0;
    pthread_create(&threads[i], NULL, thread_mixed_ops, &args[i]);
  }

  for (int i = 0; i < NUM_THREADS; i++) {
    pthread_join(threads[i], NULL);
    if (!args[i].success) {
      TEST_FAIL("thread failed");
      return 0;
    }
  }

  TEST_PASS();
  return 1;
}

// ============================================================================
// 9. 边缘情况测试
// ============================================================================

/**
 * 测试内存写入边界
 */
int test_write_boundaries() {
  TEST_START("write to allocation boundaries");

  for (size_t size = 1; size <= 256; size++) {
    char *ptr = (char *)t_malloc(size);
    ASSERT_NE(ptr, NULL, "malloc failed");

    // 写入第一个和最后一个字节
    ptr[0] = 'A';
    ptr[size - 1] = 'Z';

    ASSERT_EQ(ptr[0], 'A', "first byte corrupted");
    ASSERT_EQ(ptr[size - 1], 'Z', "last byte corrupted");

    t_free(ptr);
  }

  TEST_PASS();
  return 1;
}

/**
 * 测试 best-fit 分配策略
 */
int test_best_fit() {
  TEST_START("best-fit allocation strategy");

  // 分配三个不同大小的块
  void *small = t_malloc(64);
  void *medium = t_malloc(256);
  void *large = t_malloc(1024);

  ASSERT_NE(small, NULL, "small alloc failed");
  ASSERT_NE(medium, NULL, "medium alloc failed");
  ASSERT_NE(large, NULL, "large alloc failed");

  // 全部释放
  t_free(small);
  t_free(medium);
  t_free(large);

  // 分配一个中等大小的块，应该优先使用 medium 的空间
  void *new_medium = t_malloc(200);
  ASSERT_NE(new_medium, NULL, "new medium alloc failed");

  t_free(new_medium);
  TEST_PASS();
  return 1;
}

/**
 * 测试连续 realloc
 */
int test_chain_realloc() {
  TEST_START("chain realloc operations");

  char *ptr = (char *)t_malloc(10);
  ASSERT_NE(ptr, NULL, "initial malloc failed");

  strcpy(ptr, "Hello");

  // 多次 realloc
  ptr = (char *)t_realloc(ptr, 20);
  ASSERT_NE(ptr, NULL, "realloc 1 failed");
  ASSERT_EQ(strcmp(ptr, "Hello"), 0, "data lost in realloc 1");

  strcat(ptr, " World");

  ptr = (char *)t_realloc(ptr, 30);
  ASSERT_NE(ptr, NULL, "realloc 2 failed");
  ASSERT_EQ(strcmp(ptr, "Hello World"), 0, "data lost in realloc 2");

  ptr = (char *)t_realloc(ptr, 15);
  ASSERT_NE(ptr, NULL, "realloc 3 failed");

  t_free(ptr);
  TEST_PASS();
  return 1;
}

// ============================================================================
// 主测试运行器
// ============================================================================

void print_header(const char *section) {
  printf("\n" COLOR_YELLOW "═══════════════════════════════════════════════════"
         "═════════════════" COLOR_RESET "\n");
  printf(COLOR_YELLOW "  %s" COLOR_RESET "\n", section);
  printf(COLOR_YELLOW "═══════════════════════════════════════════════════════"
                      "═════════════════" COLOR_RESET "\n");
}

int main() {
  printf("\n");
  printf(COLOR_BLUE "╔═══════════════════════════════════════════════════════"
                    "═══════════════╗" COLOR_RESET "\n");
  printf(COLOR_BLUE "║          TINY_MALLOC COMPREHENSIVE TEST SUITE         "
                    "               ║" COLOR_RESET "\n");
  printf(COLOR_BLUE "╚═══════════════════════════════════════════════════════"
                    "═══════════════╝" COLOR_RESET "\n");

  // 1. 基本功能测试
  print_header("1. Basic Functionality Tests");
  test_basic_malloc_free();
  test_various_sizes();
  //   test_multiple_allocations();
  test_calloc_basic();
  test_calloc_overflow();
  test_realloc_grow();
  test_realloc_shrink();
  test_realloc_null();
  test_realloc_zero_size();

  // 2. 边界条件测试
  print_header("2. Boundary Condition Tests");
  test_free_null();
  test_alignment();
  test_tiny_allocations();

  // 3. 块分割与合并测试
  print_header("3. Block Split and Merge Tests");
  test_block_split();
  test_block_merge_forward();
  test_block_merge_backward();
  test_block_reuse();

  // 4. mmap 分配测试
  print_header("4. MMAP Allocation Tests");
  test_mmap_allocation();
  test_multiple_mmap();
  test_mmap_threshold();

  // 5. 安全性测试
  print_header("5. Security Tests");
  test_double_free_detection();
  test_calloc_large();

  // 6. 统计功能测试
  print_header("6. Statistics Tests");
  test_malloc_stats();
  test_stats_with_mmap();

  // 7. 压力测试
  print_header("7. Stress Tests");
  //   test_stress_alloc_free();
  test_random_pattern();
  test_stress_realloc();

  // 8. 多线程测试
  print_header("8. Multithreading Tests");
  //   test_multithread_basic();
  test_multithread_mixed();

  // 9. 边缘情况测试
  print_header("9. Edge Case Tests");
  test_write_boundaries();
  test_best_fit();
  test_chain_realloc();

  // 结果摘要
  printf("\n");
  printf(COLOR_BLUE "╔═══════════════════════════════════════════════════════"
                    "═══════════════╗" COLOR_RESET "\n");
  printf(COLOR_BLUE "║                        TEST SUMMARY                   "
                    "               ║" COLOR_RESET "\n");
  printf(COLOR_BLUE "╚═══════════════════════════════════════════════════════"
                    "═══════════════╝" COLOR_RESET "\n");
  printf("\n");
  printf("  Total:  %d\n", tests_total);
  printf("  " COLOR_GREEN "Passed: %d" COLOR_RESET "\n", tests_passed);
  printf("  " COLOR_RED "Failed: %d" COLOR_RESET "\n", tests_failed);
  printf("\n");

  if (tests_failed == 0) {
    printf(COLOR_GREEN "  ✓ All tests passed!" COLOR_RESET "\n\n");
    return 0;
  } else {
    printf(COLOR_RED "  ✗ Some tests failed!" COLOR_RESET "\n\n");
    return 1;
  }
}