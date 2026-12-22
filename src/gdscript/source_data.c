#include "source_data.h"
#include <stdlib.h>
#include "../allocators/arena.h"
#include "../strings.h"
#include "token_predicates.h"

int32_t tab_len = 8;

void get_src_range(struct src_range* dest, const source_data_t* src_data, int32_t offset, int32_t len)
{
	const char* src = src_data->src;
	const int32_t src_len = src_data->src_len;
	offset += len < 0 ? len : 0;
	len = len < 0 ? - len : len;
	int32_t line = 1;
	int32_t col = 1;
	for (int32_t i = 0; i < offset && i < src_len; ++i)
	{
		const char c = src[i];
		line += c == '\n';
		col = c == '\n' ? 1 : c == '\t' ? col + tab_len : col + 1;
	}
	dest->line0 = line;
	dest->col0 = col;
	for (int32_t i = offset; i < offset + len - 1 && i < src_len; ++i)
	{
		const char c = src[i];
		line += c == '\n';
		col = c == '\n' ? 1 : c == '\t' ? col + tab_len : col + 1;
	}
	dest->line1 = line;
	dest->col1 = col;
}

void underline_src(arena_t* dest, const source_data_t* src_data, const struct src_range* range)
{
	const char* src = src_data->src;
	const int32_t src_len = src_data->src_len;
	int32_t line = 1;
	int32_t i = 0;
	for (; i < src_len && line < range->line0; ++i)
	{
		line += src[i] == '\n';
	}
	for (; line <= range->line1 && i <= src_len; ++line, ++i)
	{
		arena_build_string_printf(dest, "%5d | ", line);
		const int32_t i0 = i;
		for (; i < src_len && src[i] != '\n'; ++i) { ; }
		int32_t col0 = 1;
		int32_t j0 = i0;
		int32_t j = i0;
		for (; j < i; ++j)
		{
			const char c = src[j];
			if (src[j] == '\t')
			{
				col0 += tab_len;
				arena_build_string_puts(dest, &STRINGN(src + j0, j - j0));
				arena_build_string_puts(dest, &STRINGN("        ", tab_len));
				j0 = j + 1;
			}
			else if (src[j] != ' ')
			{
				break;
			}
		}
		int32_t col1 = col0;
		for (; j < i; ++j)
		{
			/* if (src[j] != '\t') { arena_build_string_putc(dest, src[j]); } */
			if (src[j] != '\t') { ++col1; continue; }
			else
			{
				/* const int32_t len = j - j0 - 1; */
				/* arena_build_string_puts(dest, &STRINGN(src + j0, len > 0 ? len : 0)); */
				col1 += tab_len;
				arena_build_string_puts(dest, &STRINGN(src + j0, j - j0));
				arena_build_string_puts(dest, &STRINGN("        ", tab_len));
				j0 = j + 1;
			}
		}
		arena_build_string_puts(dest, &STRINGN(src + j0, i - j0));
		const int32_t underline0 = line == range->line0 ? range->col0 : col0;
		const int32_t underline1 = line == range->line1 ? range->col1 : col1;
		/* arena_build_string_printf(dest, "\n %d -> %d", underline0, underline1); */
		arena_build_string_puts(dest, &STRINGN("\n      | ", 9));
		// leading whitespace
		int32_t col = 1;
		j = i0;
		for (/* :^) */; col < underline0 && j < src_len; ++j)
		{
			if (src[j] != '\t')
			{
				++col;
				arena_build_string_putc(dest, ' ');
			}
			else
			{
				col += tab_len;
				arena_build_string_puts(dest, &STRINGN("        ", tab_len));
			}
		}
		arena_build_string_putc(dest, line == range->line0 ? '^' : '~');
		++col;
		for (++j ; col <= underline1 && j < src_len; ++j)
		{
			if (src[j] != '\t')
			{
				++col;
				arena_build_string_putc(dest, '~');
			}
			else
			{
				col += tab_len;
				arena_build_string_puts(dest, &STRINGN("~~~~~~~~", tab_len));
			}
		}
		arena_build_string_putc(dest, '\n');
	}
}

const int32_t parse_node_num_children(const source_data_t* source_data, const int32_t idx)
{
	int32_t res = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t child_depth = depths[idx] + 1;
		for (int32_t i = idx - 1; i > 0 && depths[i] >= child_depth; --i)
		{
			res += depths[i] == child_depth;
		}
	}
	return res;
}

const int32_t parse_node_child(const source_data_t* source_data, const int32_t idx)
{
	int32_t res = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t child_depth = depths[idx] + 1;
		int32_t i = idx - 1;
		for (; i > 0 && depths[i] >= child_depth; --i) {;}
		for (; i < idx; ++i)
		{
			if (depths[i] == child_depth)
			{
				res = i;
				break;
			}
		}
	}
	return res;
}

const int32_t parse_node_sibling(const source_data_t* source_data, const int32_t idx)
{
	int32_t res = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t depth = depths[idx];
		for (int32_t i = idx + 1; i < source_data->num_parse_nodes && depths[i] >= depth; ++i)
		{
			if (depths[i] == depth)
			{
				res = i;
				break;
			}
		}
	}
	return res;
}

const int32_t parse_node_first_sibling(const source_data_t* source_data, const int32_t idx)
{
	int32_t res = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t depth = depths[idx];
		for (int32_t i = idx + 1; i < source_data->num_parse_nodes && depths[i] >= depth; ++i)
		{
			if (depths[i] == depth)
			{
				res = i;
			}
		}
	}
	return res;
}

/* const int32_t parse_node_prev_sibling(const source_data_t* source_data, const int32_t idx) */
/* { */
/* 	int32_t res = 0; */
/* 	if (0 < idx && idx < source_data->num_parse_nodes) */
/* 	{ */
/* 		const int16_t* depths = source_data->parse_depths; */
/* 		const int16_t depth = depths[idx]; */
/* 		for (int32_t i = idx - 1; i > 0 && depths[i] >= depth; --i) */
/* 		{ */
/* 			if (depths[i] == depth) */
/* 			{ */
/* 				res = i; */
/* 				break; */
/* 			} */
/* 		} */
/* 	} */
/* 	return res; */
/* } */


const int32_t parse_node_parent(const source_data_t* source_data, const int32_t idx)
{
	int32_t res = 0;
	if (0 < idx && idx < source_data->num_parse_nodes && source_data->parse_depths[idx] > 0)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t depth = depths[idx];
		int32_t i = idx + 1;
		for (; i < source_data->num_parse_nodes && depths[i] >= depth; ++i) { ; }
		res = i;
	}
	return res;
}


const int32_t parse_node_iterate_children(int32_t* child_idx, const source_data_t* src_data, const int32_t idx)
{
	*child_idx = *child_idx > 0 ? parse_node_sibling(src_data, *child_idx) :
		parse_node_child(src_data, idx);
	return *child_idx;
}

const token_id_t parse_idx_to_token_id(const source_data_t* source_data, const int32_t idx)
{
	token_id_t res = GDSCRIPT_NONE;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		res = source_data->token_ids[source_data->parse_to_token_indices[idx]];
	}
	return res;
}


const int32_t parse_idx_to_token_offset(const source_data_t* source_data, const int32_t idx)
{
	int32_t token_offset = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		token_offset = source_data->token_offsets[source_data->parse_to_token_indices[idx]];
	}
	return token_offset;
}

const int32_t parse_idx_to_token_len(const source_data_t* source_data, const int32_t idx)
{
	int32_t token_len = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		token_len = source_data->token_lens[source_data->parse_to_token_indices[idx]];
	}
	return token_len;
}

const int32_t parse_subtree_first_token_index(const source_data_t* source_data, const int32_t idx)
{
	int32_t res = source_data->num_tokens;
	if (idx > 0)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t depth = depths[idx];
		res = real_token_p(parse_idx_to_token_id(source_data, idx)) ? source_data->parse_to_token_indices[idx] : res;
		for (int32_t i = idx - 1; i > 0 && depths[i] > depth; --i)
		{
			if (real_token_p(parse_idx_to_token_id(source_data, i)))
			{
				const int32_t temp = source_data->parse_to_token_indices[i];
				if (temp < res)
				{
					res = temp;
				}
			}
		}
	}
	return res != 0 ? res : 0;
}

const int32_t parse_subtree_last_token_index(const source_data_t* source_data, const int32_t idx)
{
	int32_t res = 0;
	if (idx > 0)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t depth = depths[idx];
		res = real_token_p(parse_idx_to_token_id(source_data, idx)) ? source_data->parse_to_token_indices[idx] : res;
		for (int32_t i = idx - 1; i > 0 && depths[i] > depth; --i)
		{
			if (real_token_p(parse_idx_to_token_id(source_data, i)))
			{
				const int32_t temp = source_data->parse_to_token_indices[i];
				if (temp > res)
				{
					res = temp;
				}
			}
		}
	}
	return res;
}


const int32_t parse_subtree_source_offset0(const source_data_t* source_data, const int32_t idx)
{
	int32_t offset = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t depth = depths[idx];
		offset = parse_idx_to_token_offset(source_data, idx);
		for (int32_t i = idx - 1; i > 0 && depths[i] > depth; --i)
		{
			int32_t temp = parse_idx_to_token_offset(source_data, i);
			if(temp < offset)
			{
				offset = temp;
			}
		}
	}
	return offset;
}


void parse_subtree_source_offset_and_len(int32_t* offset, int32_t* len, const source_data_t* source_data, const int32_t idx)
{
	*offset = 0;
	*len = 0;
	if (0 < idx && idx < source_data->num_parse_nodes)
	{
		const int16_t* depths = source_data->parse_depths;
		const int16_t depth = depths[idx];
		int32_t offset0 = parse_idx_to_token_offset(source_data, idx);
		int32_t offset1 = offset0;
		int32_t len1 = parse_idx_to_token_len(source_data, idx);
		for (int32_t i = idx - 1; i > 0 && depths[i] > depth; --i)
		{
			if (real_token_p(parse_idx_to_token_id(source_data, i)))
			{
				const int32_t offset = parse_idx_to_token_offset(source_data, i);
				if (offset <= offset0)
				{
					offset0 = offset;
				}
				else if (offset1 <= offset)
				{
					offset1 = offset;
					len1 = parse_idx_to_token_len(source_data, i);
				}
			}
		}
		*offset = offset0;
		*len = offset1 - offset0 + len1;
	}
}

void parse_subtree_source_offset_and_len_to_eol(int32_t* offset, int32_t* len, const source_data_t* src_data, const int32_t idx)
{
	*offset = 0;
	*len = 0;
	if (0 < idx && idx < src_data->num_parse_nodes)
	{
		const int32_t token_idx = src_data->parse_to_token_indices[idx];
		*offset = src_data->token_offsets[token_idx];
		int32_t i = token_idx;
		for (int32_t i = token_idx; i < src_data->num_tokens; ++i)
		{
			if (src_data->token_ids[i] != GDSCRIPT_LINE_END) { ; }
			else
			{
				*len = src_data->token_offsets[i] - *offset;
				return;
			}
		}
		*len = src_data->token_offsets[src_data->num_tokens - 1] - *offset;
	}
}
