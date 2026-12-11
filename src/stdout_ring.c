#include "stdout_ring.h"
#include <string.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "allocators/arena.h"
#include "allocators/scratch.h"
#include "memery.h"
#include "sync_addr.h"
#include "atom_ring.h"
#include "atomics.h"
#include "gdscript/source_data.h"

#define STDOUT_RING_SIZE 32768


struct atom_ring o_ring = {0};


void stdout_ring_init(void)
{
	ring_map((struct ring_buffer*)&o_ring, STDOUT_RING_SIZE, "stdout_ring");
	assert(o_ring.size == STDOUT_RING_SIZE);
}

void stdout_ring_free(void)
{
	ring_unmap((struct ring_buffer*)&o_ring);
}

static inline void print_all(char* str, int32_t len)
{
	fwrite(str, 1, len, stdout);
	/* printf("%.*s", len, str); */
	fflush(stdout);
}

static inline int32_t wake_if_waiting(_Atomic(uint32_t)* state_ptr)
{
	int32_t res = 0;
	if (fetch_and_ex(state_ptr, ~0x02, acq_rel) & 0x02)
	{
		res = sync_addr_wake_all(state_ptr);
	}
	return res;
}

int32_t stdout_ring_printf(char* format, ...)
{
	va_list va_args;
	va_start(va_args, format);
	// return lenght excludes '\0'
	const int32_t size = vsnprintf(NULL, 0, format, va_args);
	assert(size > 0);
	if (size + 1 < STDOUT_RING_SIZE)
	{
		char* dest = (char*)ATOM_RING_EVICTED;
		int32_t tail0;
		int32_t tail1;
		do
		{
			dest = atom_ring_flushing_alloc_no_tail_update(&o_ring, &tail0, &tail1, size, print_all);
		} while(dest == ATOM_RING_EVICTED);
		assert(vsnprintf(dest, size + 1, format, va_args) == size);
		while(load_ex(&o_ring.tail, acquire) != tail0)
		{ ; }
		store_ex(&o_ring.tail, tail1, release);
		wake_if_waiting(&o_ring.read_state);
	}
	else
	{
		// NOTE: printf is thread-safe, so no need to do any lock tomfoolery here
		vprintf(format, va_args);
	}
	va_end(va_args);
	return size;
}

int32_t stdout_ring_puts(const string* str)
{
	const int32_t size = str->length;
	assert(0 < size);
	if (size < STDOUT_RING_SIZE)
	{

		char* dest = (char*)ATOM_RING_EVICTED;
		int32_t tail0;
		int32_t tail1;
		do
		{
			dest = atom_ring_flushing_alloc_no_tail_update(&o_ring, &tail0, &tail1, size, print_all);
		} while(dest == ATOM_RING_EVICTED);
		memcpy(dest, str->chars, size);
		while(load_ex(&o_ring.tail, acquire) != tail0)
		{ ; }
		store_ex(&o_ring.tail, tail1, release);
		wake_if_waiting(&o_ring.read_state);
	}
	else
	{
		fwrite(str->chars, 1, size, stdout);
		/* printf("%.*s", size, str->chars); */
	}
	return size;
}

int32_t stdout_diagnostic(const source_data_t* src_data, const int32_t offset, const int32_t len, char* c_origin_file, const int32_t c_origin_line, const enum diagnostic_level lvl, char* format, ...)
{
	assert(lvl != DIAGNOSTIC_NONE);
	arena_t* dest = scratch_arena(4096);
	struct src_range range;
	get_src_range(&range, src_data, offset, len);
	switch(lvl)
	{
	case DIAGNOSTIC_ERROR:
		arena_build_string_printf(dest, "%s:%d:%d: \e[31merror:\e[39m ", src_data->path, range.line0, range.col0);
		break;
	case DIAGNOSTIC_WARN:
		arena_build_string_printf(dest, "%s:%d:%d: \e[33mwarning:\e[39m ", src_data->path, range.line0, range.col0);
		break;
	case DIAGNOSTIC_NOTE:
		arena_build_string_printf(dest, "%s:%d:%d: \e[32mnote:\e[39m ", src_data->path, range.line0, range.col0);
		break;
	}
	va_list va_args;
	va_start(va_args, format);
	const int32_t size = vsnprintf(NULL, 0, format, va_args);
	va_end(va_args);
	va_start(va_args, format);
	arena_build_string_vnprintf(dest, size, format, va_args);
	va_end(va_args);
	arena_build_string_putc(dest, '\n');
	if (c_origin_file != NULL)
	{
		arena_build_string_printf(dest, "> from %s:%d\n", c_origin_file, c_origin_line);
	}
	/* arena_build_string_vsprintf(dest, "\tline0: %d, line1: %d, col0: %d, col1: %d\n", range.line0, range.line1, range.col0, range.col1); */
	if (src_data != &test_src)
	{
		/* arena_build_string_printf(dest, "  gdscript range: %d:%d to %d:%d\n", */
		/* 						  range.line0, range.col0, */
		/* 						  range.line1, range.col1); */
		underline_src(dest, src_data, &range);
	}
	stdout_ring_puts((string*)dest);
}


int32_t stdout_ring_flush(void)
{
	atom_ring_flush(&o_ring, print_all);
}
