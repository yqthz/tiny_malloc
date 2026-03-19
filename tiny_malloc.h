#ifndef TINY_MALLOC_H
#define TINY_MALLOC_H

#include <stddef.h>
#include <stdio.h>

#define MAGIC_NUMBER 0xDEADBEEF
#define CANARY_VALUE 0xCAFEBABEDEADBEEFULL
#define CANARY_SIZE sizeof(uint64_t)

struct Header {
  size_t magic_number;
  size_t size;        // 内存块大小
  int isFree;         // 是否空闲
  struct Block *next; // 指向下一个 block
  struct Block *prev; // 执行上一个 block
  int isMmap;         // 是否是 mmap 分配的
};

struct Block {
  struct Header header; // 元数据
  char data[];          // 用户数据
};

void *t_malloc(size_t size);

void t_free(void *p);

void *t_calloc(size_t n, size_t size);

void *t_realloc(void *ptr, size_t size);

void t_malloc_stats(size_t *total_allocated, size_t *allocation_count);

#endif