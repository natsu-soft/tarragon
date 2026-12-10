#ifndef STDOUT_RING_H
#define STDOUT_RING_H

#include <stdint.h>
#include "strings.h"
#include "gdscript/source_data_types.h"
#include "gdscript/diagnostics_types.h"

void stdout_ring_init(void);
void stdout_ring_free(void);

int32_t stdout_ring_printf(char* format, ...);
int32_t stdout_ring_puts(const string* str);
int32_t stdout_diagnostic(const source_data_t* src_data, const int32_t offset, const int32_t len, char* c_origin_file, const int32_t c_origin_line, const enum diagnostic_level lvl, char* format, ...);
int32_t stdout_ring_flush(void);

#endif /* End STDOUT_RING_H */
