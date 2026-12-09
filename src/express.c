#include <stdio.h>
#include <unistd.h>
#define LOG_FILE_HERE
#include "logger.h"
#include "job.h"
#include "file_sys.h"
#include "stdout_ring.h"
#include "allocators/scratch.h"
#include "allocators/workpad.h"
#include "gdscript/source_data.h"
#include "gdscript/token_ids_types.h"
#include "gdscript/lex.h"
#include "gdscript/parse.h"

static void print_sexp(const source_data_t* src_data, const int32_t idx);
static void print_parse_arrays(const char* src, const source_data_t* src_data);
static void print_parse_table(const char* src, const source_data_t* src_data);
static void print_ids(source_data_t const* src_data);

int main(int argc, char** argv)
{
	int32_t ret = 0;
	LOG_INIT("express.log");
	jobs_init(4, 4096);
	jobs_add_initializer(stdout_ring_init);
	jobs_add_initializer(scratch_init);
	jobs_add_initializer(workpad_init);
	jobs_add_initializer(lex_init);
	jobs_sync();
	int32_t src_len;
	char* src = fs_read("RewindAbility.gd", &src_len);
	arena_t* lex_arena = workpad_checkout(lex_backing_size(src_len));
	arena_t* lex_work = workpad_checkout(lex_work_size(src_len));
	source_data_t src_data = { .src = src, .path = "RewindAbility.gd", .src_len = src_len };
	int32_t num = lex(&src_data, lex_arena, lex_work, src, src_len);
	/* print_ids(&src_data); */
	stdout_ring_flush();
	if (num == 0)
	{
		ret = 1;
		goto exit;
	}
	arena_t* p_arena = workpad_checkout(parse_backing_size(num));
	num = parse(&src_data, p_arena, lex_work);
	/* print_parse_arrays(src, &src_data); */
	print_parse_table(src, &src_data);
exit:
	return ret;
	sleep(1);
	jobs_finish();
	LOG_END();
	// cleanup all the rings PLEASE
	return ret;
}

static void print_parse_arrays(const char* src, const source_data_t* src_data)
{
	int16_t* depths = src_data->parse_depths;
	int32_t* index = src_data->parse_to_token_indices + 1;
	for (int32_t i = 0; i < src_data->num_parse_nodes; ++i, ++index)
	{
		switch(parse_idx_to_token_id(src_data, i))
		{
		#define X(ID) \
		case PARSE_##ID:					\
			printf("%d:<" #ID ">, ", depths[i]); \
			break;
		PARSE_IDS
		#undef X
		case GDSCRIPT_NONE:
			printf("%d:<GDSCRIPT_NONE>", depths[i]);
			break;
		case GDSCRIPT_FUNC:
			printf("%d:<GDSCRIPT_FUNC>", depths[i]);
			break;
		case GDSCRIPT_LINE_END:
			printf("%d:\n", depths[i]);
			break;
		default:
			printf("%d:%.*s, ", depths[i], parse_idx_to_token_len(src_data, i), src + parse_idx_to_token_offset(src_data, i));
		}
	}
}

static void print_sexp(const source_data_t* src_data, const int32_t idx)
{
	const uint8_t children_p = parse_node_num_children(src_data, idx) > 0;
	if (children_p)
	{
		putc('(', stdout);
	}
	switch(parse_idx_to_token_id(src_data, idx))
	{
	#define X(ID) case PARSE_##ID: printf("#" #ID); break;
		PARSE_IDS
	#undef X
	case TOKEN_START: printf("TOKEN_START"); break;
	case GDSCRIPT_LINE_END: printf("\\n"); break;
	/* #define X(A,...) case GDSCRIPT_##A: printf("GDSCRIPT_" #A); break; */
	/* GDSCRIPT_BUILTIN_TOKENS */
	/* #undef X */
	case GDSCRIPT_PAREN_OPEN: printf("#PAREN_OPEN"); break;
	case GDSCRIPT_PAREN_CLOSE: printf("#PAREN_CLOSE"); break;
	case GDSCRIPT_UNKNOWN_ANNOTATION: printf("#UNKNOWN_ANNOTATION"); break;
	default:
		printf("%.*s", parse_idx_to_token_len(src_data, idx), src_data->src + parse_idx_to_token_offset(src_data, idx));
	}
	if (children_p)
	{
		int32_t i = parse_node_child(src_data, idx);
		do
		{
			putc(' ', stdout);
			print_sexp(src_data, i);
		} while((i = parse_node_sibling(src_data, i)));
		putc(')', stdout);
	}
}

static void print_parse_table(const char* src, const source_data_t* src_data)
{
	int16_t* depths = src_data->parse_depths;
	int32_t* index = src_data->parse_to_token_indices + 1;
	for (int32_t i = 1; i < src_data->num_parse_nodes; ++i, ++index)
	{
		if (depths[i] == 0)
		{
			print_sexp(src_data, i);
			putc('\n', stdout);
			putc('\n', stdout);
			/* struct parse_node* node = parse_node(scratch_arena(16384), src_data, i); */
			/* parse_node_sexp(node, token_table); */
			/* parse_node_sexp(node, src_data); */
			/* printf("\n"); */
		}
		else if (0)
		{
				/* printf("%d:", depths[i]); */
			switch(src_data->token_ids[*index])
			{
			case GDSCRIPT_NONE: printf("[ NONE ] "); break;
			#define X(A) \
			case PARSE_##A: \
				printf("[ PARSE_" #A " ] "); \
				break;
			PARSE_IDS
			#undef X
			case GDSCRIPT_LINE_END: putc('\n', stdout); break;
			case GDSCRIPT_MISSING_PAREN_CLOSE: printf("missing:) "); break;
			case GDSCRIPT_MISSING_BRACE_CLOSE: printf("missing:} "); break;
			case GDSCRIPT_MISSING_BRACKET_CLOSE: printf("missing:] "); break;
			default:
				printf("%.*s ", src_data->token_lens[index[i]], src + src_data->token_offsets[index[i]]);
			}
		}
	}
}

static void print_ids(source_data_t const* src_data)
{
	char const* src = src_data->src;
	int8_t newline = 1;
	int32_t depth = 0;
	for (int32_t i = TOKEN_START; i < src_data->num_tokens; ++i)
	{
		if (newline)
		{
			for (int32_t j = 0; j < depth; ++j) printf("    ");
			newline = 0;
		}
		const token_id_t id = src_data->token_ids[i];
		if (id == GDSCRIPT_LINE_END)
		{
			printf("$ENDL\n");
			newline = 1;
			continue;
		}
		else
		{
			switch(id)
			{
				#define X(ID,...) case GDSCRIPT_##ID: printf(#ID " "); break;
				GDSCRIPT_BUILTIN_TOKENS
				#undef X
				/* case GDSCRIPT_ERROR: */
				/* 	printf("$ERR "); */
				/* 	break; */
				case GDSCRIPT_EOF:
					printf("$EOF\n");
					break;
				case GDSCRIPT_SCOPE_OPEN:
					++depth;
					printf("{\n");
					newline = 1;
					break;
				case GDSCRIPT_SCOPE_CLOSE:
					--depth;
					printf("\b\b\b\b}\n");
					newline = 1;
					break;
				default:
					{
						const int32_t len = src_data->token_lens[i];
						const char* token = src + src_data->token_offsets[i];
						if (id == GDSCRIPT_IDENTIFIER)
						{
							printf("(var %.*s) ", src_data->token_lens[i], src + src_data->token_offsets[i]);
						}
						else if (id == GDSCRIPT_NUMBER)
						{
							printf("(num %.*s) ", src_data->token_lens[i], src + src_data->token_offsets[i]);
						}
						else if (id == GDSCRIPT_STRING)
						{
							printf("(str %.*s) ", src_data->token_lens[i], src + src_data->token_offsets[i]);
						}
						#define X(ID) else if (id == GDSCRIPT_##ID) { printf("(error " #ID ")"); }
						GDSCRIPT_ERRORS
						#undef X
					}
			}
		}
	}
}
