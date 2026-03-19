#include "tiny_malloc.h"
#include <assert.h>
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

struct Block *block_list = NULL;
static pthread_mutex_t malloc_lock = PTHREAD_MUTEX_INITIALIZER;
const size_t MIN_SPLIT_SIZE = 512;
const size_t MMAP_THRESHOLD = 128 * 1024;
static atomic_size_t total_allocated = 0;  // 当前分配的字节数
static atomic_size_t allocation_count = 0; // 当前分配块数

void split_block(struct Block *p, size_t size) {
  struct Block *new_block =
      (struct Block *)((char *)p + sizeof(struct Block) + size + CANARY_SIZE);
  new_block->header.size =
      p->header.size - size - sizeof(struct Block) - CANARY_SIZE;
  new_block->header.isFree = 1;
  new_block->header.next = p->header.next;
  new_block->header.prev = p;
  new_block->header.magic_number = MAGIC_NUMBER;

  p->header.size = size;
  uint64_t *p_canary_ptr =
      (uint64_t *)((char *)p + sizeof(struct Block) + size);
  *p_canary_ptr = CANARY_VALUE;
  if (p->header.next) {
    p->header.next->header.prev = new_block;
  }
  p->header.next = new_block;
}

struct Block *merge_free_block(struct Block *prev, struct Block *block) {
  assert(prev->header.isFree == 1);
  assert(block->header.isFree == 1);

  struct Block *new_block = prev;
  new_block->header.next = block->header.next;
  if (block->header.next) {
    block->header.next->header.prev = new_block;
  }
  new_block->header.size = prev->header.size + block->header.size +
                           sizeof(struct Block) + CANARY_SIZE;
  block->header.prev = NULL;
  block->header.next = NULL;
  return new_block;
}

struct Block *find_free_block(size_t size) {
  struct Block *p = block_list;
  struct Block *best_block = NULL;
  size_t best_size = SIZE_MAX;

  while (p) {
    if (p->header.size >= size && p->header.isFree) {
      if (p->header.size == size) {
        p->header.isFree = 0;
        return p;
      }
      if (p->header.size > size && p->header.size < best_size) {
        best_block = p;
        best_size = p->header.size;
      }
    }
    p = p->header.next;
  }

  if (best_block) {
    if (best_size >=
        MIN_SPLIT_SIZE + size + sizeof(struct Block) + CANARY_SIZE) {
      split_block(best_block, size);
    }
    best_block->header.isFree = 0;
    return best_block;
  }

  return NULL;
}

static void print_block_list() {
  struct Block *p = block_list;
  while (p) {
    printf("%p -> ", p);
    p = p->header.next;
  }
  printf("NULL\n");
}

void *t_malloc(size_t size) {
  // 查找符合条件的 block
  size = (size + 7) & ~7; // 对齐到 8 字节

  pthread_mutex_lock(&malloc_lock);

  struct Block *block = find_free_block(size);
  if (block) {
    total_allocated += block->header.size;
    allocation_count++;
    pthread_mutex_unlock(&malloc_lock);
    return block->data;
  }

  // 没有符合条件的 block
  size_t block_size = size + sizeof(struct Block) + CANARY_SIZE;
  void *p = NULL;

  if (block_size >= MMAP_THRESHOLD) {
    // 使用 mmap 分配
    pthread_mutex_unlock(&malloc_lock);
    p = mmap(NULL, block_size, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
      return NULL;
    }
    ((struct Block *)p)->header.magic_number = MAGIC_NUMBER;
    ((struct Block *)p)->header.isMmap = 1;
    ((struct Block *)p)->header.size = size;
    ((struct Block *)p)->header.isFree = 0;
    ((struct Block *)p)->header.next = NULL;
    ((struct Block *)p)->header.prev = NULL;

    uint64_t *canary_ptr =
        (uint64_t *)((char *)p + sizeof(struct Block) + size);
    *canary_ptr = CANARY_VALUE;

    total_allocated += size;
    allocation_count++;

    return ((struct Block *)p)->data;
  }

  // 调用 sbrk 申请内存
  p = sbrk(block_size);
  if (p == (void *)-1) {
    pthread_mutex_unlock(&malloc_lock);
    return NULL;
  }
  ((struct Block *)p)->header.isMmap = 0;
  ((struct Block *)p)->header.magic_number = MAGIC_NUMBER;
  ((struct Block *)p)->header.next = block_list;
  ((struct Block *)p)->header.prev = NULL;
  ((struct Block *)p)->header.isFree = 0;
  ((struct Block *)p)->header.size = size;

  uint64_t *canary_ptr = (uint64_t *)((char *)p + sizeof(struct Block) + size);
  *canary_ptr = CANARY_VALUE;

  if (block_list) {
    block_list->header.prev = (struct Block *)p;
  }
  block_list = (struct Block *)p;

  // print_block_list();

  total_allocated += size;
  allocation_count++;

  void *result = block_list->data;
  pthread_mutex_unlock(&malloc_lock);

  return result;
}

void t_free(void *p) {
  if (p == NULL) {
    return;
  }
  struct Block *block = (struct Block *)((char *)p - sizeof(struct Block));

  if (block->header.isFree) {
    fprintf(stderr, "WARNING: Double free detected at %p\n", p);
    return;
  }
  if (block->header.magic_number != MAGIC_NUMBER) {
    fprintf(stderr, "WARNING: Invalid magic number detected at %p\n", p);
    return;
  }
  uint64_t *canary_ptr =
      (uint64_t *)((char *)block + sizeof(struct Block) + block->header.size);
  if (*canary_ptr != CANARY_VALUE) {
    fprintf(stderr,
            "ERROR: Buffer overflow detected at %p ,Canary was overwritten\n",
            p);
  }

  if (block->header.isMmap) {
    total_allocated -= block->header.size;
    allocation_count--;
    munmap(block, block->header.size + sizeof(struct Block) + CANARY_SIZE);
    return;
  }

  pthread_mutex_lock(&malloc_lock);

  block->header.isFree = 1;
  total_allocated -= block->header.size;
  allocation_count--;

  struct Block *ptr = NULL;
  if (block->header.prev && block->header.prev->header.isFree) {
    ptr = merge_free_block(block->header.prev, block);
  }
  if (ptr && ptr->header.next && ptr->header.next->header.isFree) {
    ptr = merge_free_block(ptr, ptr->header.next);
  } else if (!ptr && block->header.next && block->header.next->header.isFree) {
    ptr = merge_free_block(block, block->header.next);
  }

  // print_block_list();

  pthread_mutex_unlock(&malloc_lock);
}

void *t_calloc(size_t n, size_t size) {
  if (n != 0 && size > SIZE_MAX / n) {
    return NULL;
  }
  void *block = t_malloc(n * size);
  if (block == NULL) {
    return NULL;
  }
  if (n * size < MMAP_THRESHOLD) {
    memset(block, 0, n * size);
  }
  return block;
}

void *t_realloc(void *ptr, size_t size) {
  if (ptr == NULL) {
    return t_malloc(size);
  }
  if (size == 0) {
    t_free(ptr);
    return NULL;
  }

  size_t old_size =
      ((struct Block *)((char *)ptr - sizeof(struct Block)))->header.size;

  void *block = t_malloc(size);
  if (block == NULL) {
    return NULL;
  }
  size_t copy_size = old_size > size ? size : old_size;
  memcpy(block, ptr, copy_size);
  t_free(ptr);

  return block;
}

void t_malloc_stats(size_t *allocated, size_t *count) {
  pthread_mutex_lock(&malloc_lock);
  if (allocated) {
    *allocated = total_allocated;
  }
  if (count) {
    *count = allocation_count;
  }
  pthread_mutex_unlock(&malloc_lock);
}