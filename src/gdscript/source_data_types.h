#ifndef SOURCE_TYPES_H
#define SOURCE_TYPES_H

#include <stdint.h>

typedef struct source_data_t
{
	char* src;
	char* path; // TODO
	int32_t* token_offsets;
	int32_t* token_lens;
	enum token_id_t* token_ids;
	int32_t* parse_to_token_indices;
	int16_t* parse_depths;
	int32_t src_len;
	int32_t num_tokens;
	int32_t num_parse_nodes;
} source_data_t;

static source_data_t test_src = { .path = "test_src" };

struct src_range
{
	int32_t line0;
	int32_t line1;
	int32_t col0;
	int32_t col1;
};


#endif /* End SOURCE_TYPES_H */
