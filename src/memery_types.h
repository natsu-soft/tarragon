#ifndef MEMERY_TYPES_H
#define MEMERY_TYPES_H

#include <stdint.h>

#define PAGE_SIZE 4096
#define KB 1024
#define MB 1048576
#define GB 1073741824

enum memery_enums
{
	ENTIRE_FILE = -1,
};

typedef struct file_handle
{
	uint64_t opaque;
} file_handle;

typedef struct virtual_buffer
{
	void* addr;
	int32_t size;
} virtual_buffer;

typedef struct virtual_file
{
	char* contents;
	int32_t size;
	struct file_handle handle;
} virtual_file;

// NOTE: REORDER & DIE
typedef struct ring_buffer
{
	void* addr;
	int32_t size;
	int fd; // note this gets closed automagically once all references dropped SO YOU HAVE TO KEEP THE FD
	int32_t head;
	int32_t tail;
} ring_buffer;

#endif /* End MEMERY_TYPES_H */
