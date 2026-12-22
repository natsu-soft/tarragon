#include "syntax.h"
#include <assert.h>
#include <string.h>
#include <stdatomic.h>
#include <stdbool.h>
#include "diagnostics_types.h"
#include "token_ids_types.h"
#include "token_predicates.h"
#include "source_data.h"
#include "../stdout_ring.h"
#include "../allocators/arena.h"
#include "../allocators/scratch.h"
#include "../allocators/workpad.h"
#include "../job.h"
#include "../bitset.h"
#include "../macro_stack.h"
STACK(i32, int32_t);

#define nil_index (0)

struct metadata_header
{
	source_data_t* src_data;
	struct bitset* index_set;
	struct bitset* semantic_set;
};

enum header_fsm_state
{
	HEADER_FSM_EXPECTING_ANNOTATION = 0x00,
	HEADER_FSM_EXPECTING_CLASS_NAME,
	HEADER_FSM_EXPECTING_EXTENDS,
	HEADER_FSM_EXIT,
};

static_assert(sizeof(struct metadata_header) % sizeof(int32_t) == 0, "ERROR: sizeof(struct metadata_header) must be divisible by 32 because of degenerate memes");

// NOTE: passing in ptrs to index because it also doubles as the offset - 1 to metadata_header
static void check_parse_header(int32_t* idx_ptr, struct thread_context* ctx);
static enum header_fsm_state header_annotation_state(const token_id_t id, int32_t* cursor, struct i32_stack* index_stack, struct metadata_header const* header);
static enum header_fsm_state header_class_name_state(const token_id_t id, int32_t* cursor, struct i32_stack* index_stack, struct metadata_header const* header);
static enum header_fsm_state header_extends_state(const token_id_t id, int32_t* cursor, struct i32_stack* index_stack, struct metadata_header const* header);

static void check_node(int32_t* idx_ptr, struct thread_context* ctx);
static void check_line(struct metadata_header const* header, const int32_t idx);

static void check_annotation_abstract(uint8_t* header_flags, struct metadata_header* header, const int32_t tool_idx);
static void check_annotations(struct metadata_header const* header, const int32_t idx);

static void check_unary_operation(struct metadata_header* header, const int32_t idx);
static void check_binary_operation(struct metadata_header* header, const int32_t idx);
static void check_period_expression(struct metadata_header* header, const int32_t idx);
static void check_return_value(struct metadata_header* header, const int32_t idx);
static void check_type_specifier(struct metadata_header* header, const int32_t idx);

static void check_func_call(struct metadata_header* header, const int32_t idx);
static void check_func_decl(struct metadata_header* header, const int32_t idx);

static void check_parse_group(struct metadata_header* header, const int32_t idx);
static void check_parse_array(struct metadata_header* header, const int32_t idx);

static bool valid_period_expr(source_data_t const* src_data, const int32_t idx);
static inline int32_t num_annotation_params(source_data_t const* src_data, const int32_t idx);



void syntax_check(struct bitset* index_set, struct bitset* semantic_set, source_data_t* src_data)
{
	arena_t* workpad = workpad_checkout(sizeof(struct metadata_header) + src_data->num_parse_nodes * sizeof(int32_t) + 32);
	arena_align2(workpad, 32);
	struct metadata_header* header = arena_alloc(workpad, sizeof *header);
	*header = (struct metadata_header)
	{
		.src_data = src_data,
		.index_set = index_set,
		.semantic_set = semantic_set,
	};
	int32_t* indices = arena_alloc(workpad, src_data->num_parse_nodes * sizeof *indices);
	assert(((struct metadata_header*)indices) - 1 == header);
	for (int32_t i = 0; i < src_data->num_parse_nodes; ++i)
	{
		indices[i] = i;
	}
	int32_t idx = 1;
	for(; idx < src_data->num_parse_nodes && src_data->parse_depths[idx] > 0; ++idx) { /* FF to next root node */; }
	if (parse_idx_to_token_id(src_data, idx) == PARSE_HEADER)
	{
		jobs_add(check_parse_header, indices + idx);
	}
	else
	{
		idx = 1;
	}
	jobs_distribute(check_node, indices + idx, src_data->num_parse_nodes - idx, sizeof *indices);
	jobs_sync();
}


static void check_parse_header(int32_t* idx_ptr, struct thread_context* ctx)
{
	const int32_t idx = *idx_ptr;
	struct metadata_header* header = ((struct metadata_header*)(idx_ptr - idx)) - 1;
	source_data_t* src_data = header->src_data;
	int32_t cursor = parse_node_child(src_data, idx);
	uint32_t state = HEADER_FSM_EXPECTING_ANNOTATION;
	struct i32_stack index_stack =
	{
		.buffer = scratch_alloc(1024),
		.cap = 1024 >> 6
	};
	while (cursor != 0)
	{
		token_id_t id = parse_idx_to_token_id(src_data, cursor);
		while (id == GDSCRIPT_LINE_END || id == GDSCRIPT_SEMICOLON)
		{
			i32_stack_push(&index_stack, cursor);
			cursor = parse_node_child(src_data, cursor);
			id = parse_idx_to_token_id(src_data, idx);
		}
		switch (state)
		{
		case HEADER_FSM_EXPECTING_ANNOTATION:
			state = header_annotation_state(id, &cursor, &index_stack, header);
			break;
		case HEADER_FSM_EXPECTING_CLASS_NAME:
			state = header_class_name_state(id, &cursor, &index_stack, header);
			break;
		case HEADER_FSM_EXPECTING_EXTENDS:
			state = header_extends_state(id, &cursor, &index_stack, header);
			break;
		case HEADER_FSM_EXIT:
			break;
		}
		cursor = parse_node_sibling(src_data, cursor);
		while (cursor == 0 && index_stack.size > 0)
		{
			cursor = parse_node_sibling(src_data, i32_stack_pop(&index_stack));
		}

	}
	if (cursor != 0)
	{
		const int32_t i0 = parse_subtree_first_token_index(src_data, cursor);
		const int32_t i1 = parse_subtree_last_token_index(src_data, idx);
		const int32_t offset = src_data->token_offsets[i0];
		const int32_t len = src_data->token_offsets[i1] + src_data->token_lens[i1] - offset;
		stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
						  ERR_UNEXPECTED_PREAMBLE_TOKEN, len, src_data->src + offset);
	}
}

static enum header_fsm_state header_annotation_state(const token_id_t id, int32_t* cursor, struct i32_stack* index_stack, struct metadata_header const* header)
{
	struct source_data_t* src_data = header->src_data;
	enum header_fsm_state res = HEADER_FSM_EXPECTING_ANNOTATION;
	if (id == PARSE_ANNOTATIONS)
	{
		i32_stack_push(index_stack, *cursor);
		*cursor = parse_node_child(header->src_data, *cursor);
	}
	else if (id == GDSCRIPT_ABSTRACT || id == GDSCRIPT_TOOL)
	{
		if (parse_node_num_children(header->src_data, *cursor) > 0)
		{
			int32_t offset, len;
			parse_subtree_source_offset_and_len(&offset, &len, header->src_data, *cursor);
			stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
							  ERR_ANNOTATION_NOT_PARAMETERIZABLE, parse_idx_to_token_len(src_data, *cursor),
							  src_data->src + parse_idx_to_token_offset(src_data, *cursor));
		}
		res = HEADER_FSM_EXPECTING_CLASS_NAME;
	}
	else if (annotation_p(id))
	{
		int32_t offset, len;
		parse_subtree_source_offset_and_len(&offset, &len, header->src_data, *cursor);
		stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
						  ERR_MISPLACED_ANNOTATION, parse_idx_to_token_len(src_data, *cursor),
						  src_data->src + parse_idx_to_token_offset(src_data, *cursor));
	}
	else if (id == GDSCRIPT_CLASS_NAME)
	{
		res = header_class_name_state(id, cursor, index_stack, header);
	}
	else if (id == GDSCRIPT_EXTENDS)
	{
		res = header_extends_state(id, cursor, index_stack, header);
	}
	else
	{
		int32_t offset, len;
		parse_subtree_source_offset_and_len(&offset, &len, src_data, *cursor);
		stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
						  ERR_UNEXPECTED_PREAMBLE_TOKEN, len, src_data->src + offset);
	}
	return res;
}

static enum header_fsm_state header_class_name_state(const token_id_t id, int32_t* cursor, struct i32_stack* index_stack, struct metadata_header const* header)
{
	source_data_t* src_data = header->src_data;
	enum header_fsm_state res = HEADER_FSM_EXPECTING_CLASS_NAME;
	if (id == GDSCRIPT_CLASS_NAME)
	{
		int32_t child_idx = parse_node_child(header->src_data, *cursor);
		// N.B. class_name has either zero or 1 child so you can just check if child index != 0
		if (child_idx == 0)
		{
			const int32_t offset = parse_idx_to_token_offset(src_data, *cursor);
			const int32_t len = parse_idx_to_token_len(src_data, *cursor);
			stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__, ERR_UNFOLLOWED_CLASS_NAME);
		}
		else if (parse_idx_to_token_id(src_data, child_idx) != GDSCRIPT_IDENTIFIER)
		{
			const int32_t offset = parse_idx_to_token_offset(src_data, child_idx);
			const int32_t len = parse_idx_to_token_len(src_data, child_idx);
			stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
							  ERR_NON_IDENTIFIER_CLASS_NAME, len, src_data->src + offset);
		}
		else
		{
			bitset_add(header->index_set, *cursor);
		}
		res = HEADER_FSM_EXPECTING_EXTENDS;
	}
	else if (id == GDSCRIPT_EXTENDS)
	{
		res = header_extends_state(id, cursor, index_stack, header);
	}
	else if (id == PARSE_ANNOTATIONS)
	{
		i32_stack_push(index_stack, *cursor);
		*cursor = parse_node_child(header->src_data, *cursor);
	}
	else if (annotation_p(id))
	{
		const int32_t offset = parse_idx_to_token_offset(src_data, *cursor);
		const int32_t len = parse_idx_to_token_len(src_data, *cursor);
		stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
						  ERR_MISPLACED_ANNOTATION, len, src_data->src + offset);
	}
	else
	{
		int32_t offset, len;
		parse_subtree_source_offset_and_len(&offset, &len, src_data, *cursor);
		stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
						  ERR_EXPECTED_CLASS_NAME, len, src_data->src + offset);
	}
	return res;
}

static enum header_fsm_state header_extends_state(const token_id_t id, int32_t* cursor, struct i32_stack* index_stack, struct metadata_header const* header)
{
	enum header_fsm_state res = HEADER_FSM_EXPECTING_EXTENDS;
	source_data_t* src_data = header->src_data;
	if (id == GDSCRIPT_EXTENDS)
	{
		const int32_t child_idx = parse_node_child(src_data, *cursor);
		const token_id_t child_id = parse_idx_to_token_id(src_data, child_idx);
		if (child_idx == 0)
		{
			const int32_t offset = parse_idx_to_token_offset(src_data, *cursor);
			const int32_t len = parse_idx_to_token_len(src_data, *cursor);
			stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
							  ERR_UNFOLLOWED_EXTENDS, len, src_data->src + offset);
		}
		else if (!valid_period_expr(src_data, child_id) && child_id != GDSCRIPT_STRING)
		{
			int32_t offset, len;
			parse_subtree_source_offset_and_len(&offset, &len, src_data, child_idx);
			stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
							  ERR_BAD_EXTENDS, len, src_data->src + offset);
		}
		else
		{
			bitset_add(header->semantic_set, *cursor);
		}
		res = HEADER_FSM_EXIT;
	}
	else if (id == PARSE_ANNOTATIONS)
	{
		i32_stack_push(index_stack, *cursor);
		*cursor = parse_node_child(header->src_data, *cursor);
	}
	else if (annotation_p(id))
	{
		const int32_t offset = parse_idx_to_token_offset(src_data, *cursor);
		const int32_t len = parse_idx_to_token_len(src_data, *cursor);
		stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
						  ERR_MISPLACED_ANNOTATION, len, src_data->src + offset);
	}
	else /* TODO: unique diagnostics for class_name, @abstract, @tool, etc. */
	{
		int32_t offset, len;
		parse_subtree_source_offset_and_len(&offset, &len, src_data, *cursor);
		stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
						  ERR_EXPECTED_EXTENDS, len, src_data->src + offset);
	}
	return res;
}

static void check_annotations(struct metadata_header const* header, const int32_t idx)
{
	source_data_t const* src_data = header->src_data;
	int32_t cursor = parse_node_child(header->src_data, idx);
	// cursor WILL != 0 at the start, so dont worry about it :)
	int32_t offset;
	int32_t len;
	int32_t num_params;
	while(cursor != 0)
	{
		const token_id_t annotation_id = parse_idx_to_token_id(src_data, cursor);
		num_params = num_annotation_params(src_data, cursor);
		switch (annotation_id)
		{
		case GDSCRIPT_UNKNOWN_ANNOTATION:
			offset = parse_idx_to_token_offset(src_data, cursor);
			len = parse_idx_to_token_offset(src_data, cursor);
			stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__,
							  ERR_UNKNOWN_ANNOTATION, len, src_data->src + offset);
			break;
#define X(ID, _, __, MIN, MAX) case GDSCRIPT_##ID: \
			if (MIN == 0 && MAX == 0 && num_params != 0) \
			{ \
				offset = parse_idx_to_token_offset(src_data, cursor); \
				len = parse_idx_to_token_offset(src_data, cursor); \
				stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__, \
								  ERR_ANNOTATION_NOT_PARAMETERIZABLE, len, src_data->src + offset); \
			} \
			else if(num_params < MIN) \
			{ \
				offset = parse_idx_to_token_offset(src_data, cursor); \
				len = parse_idx_to_token_offset(src_data, cursor); \
				stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__, \
								  ERR_ANNOTATION_PARAM_MIN_COUNT, len, src_data->src + offset, \
								  MIN, num_params);								\
			} \
			else if (MAX != -1 && MAX < num_params) \
			{ \
				offset = parse_idx_to_token_offset(src_data, cursor); \
				len = parse_idx_to_token_offset(src_data, cursor); \
				stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__, \
								  ERR_ANNOTATION_PARAM_MAX_COUNT, len, src_data->src + offset, \
								  MAX, num_params);								\
			} \
			break;
		GDSCRIPT_ANNOTATIONS
			#undef X
		}
		// just fuck my branch prediction up
		if (annotation_id != GDSCRIPT_TOOL) { ; }
		else
		{
			offset = parse_idx_to_token_offset(src_data, cursor);
			len = parse_idx_to_token_offset(src_data, cursor);
			stdout_diagnostic(src_data, offset, len, __FILE__, __LINE__, ERR_LATE_TOOL);
		}
	}
}


static void check_node(int32_t* idx_ptr, struct thread_context* ctx)
{
	const int32_t idx = *idx_ptr;
	struct metadata_header* header = ((struct metadata_header*)(idx_ptr - idx)) - 1;
	switch (parse_idx_to_token_id(header->src_data, idx))
	{
	case GDSCRIPT_LINE_END: __attribute__((fallthrough));
	case GDSCRIPT_SEMICOLON:
		check_line(header, idx);
		break;
	case PARSE_FUNC_CALL:
		bitset_add(header->semantic_set, idx);
		break;
	case PARSE_ANNOTATIONS: check_annotations(header, idx); break;
	default: /* lol. lmao even. */;
	}
}

// idx is a line end OR a semicolon
// therefor to find a LINE's context go up
// if scope
static void check_line(struct metadata_header const* header, const int32_t idx)
{
	source_data_t const* src_data = header->src_data;
	token_id_t context = GDSCRIPT_NONE;
	for (int32_t i = parse_node_parent(src_data, idx);
		 i != 0;
		 i = parse_node_parent(src_data, idx))
	{
		token_id_t context = parse_idx_to_token_id(src_data, i);
		if (context == GDSCRIPT_LINE_END || context == GDSCRIPT_SEMICOLON)
		{
			int32_t temp = parse_node_child(src_data, i);
			context = parse_idx_to_token_id(src_data, temp);
		check_context:
			if ((GDSCRIPT_IF <= context && context <= GDSCRIPT_MATCH) ||
				context == GDSCRIPT_CLASS)
			{
				break;
			}
			else if (context == PARSE_ANNOTATIONS)
			{
				context = parse_idx_to_token_id(src_data, parse_node_sibling(src_data, temp));
				goto check_context;
			}
		}
		else if (context == PARSE_LAMBDA)
		{
			break;
		}
	}
	int32_t cursor = parse_node_child(src_data, idx);
	// NOTE: don't descend
	while(cursor != 0)
	{
	}
}

static void check_unary_operation(struct metadata_header* header, const int32_t idx)
{
	if (parse_node_num_children(header->src_data, idx) != 1)
	{
		// TODO: diagnostic
	}
	else
	{
		bitset_add(header->semantic_set, idx);
	}
}

static void check_binary_operation(struct metadata_header* header, const int32_t idx)
{
	if (parse_node_num_children(header->src_data, idx) != 2)
	{
		// TODO: diagnostic
	}
	else
	{
		bitset_add(header->semantic_set, idx);
	}
}

static void check_period_expression(struct metadata_header* header, const int32_t idx)
{
	if (parse_node_num_children(header->src_data, idx) != 2)
	{
		// TODO: diagnostics
	}
	else
	{
		bitset_add(header->semantic_set, idx);
		int32_t i = parse_node_child(header->src_data, idx);
		token_id_t id = parse_idx_to_token_id(header->src_data, i);
		if (!(id == GDSCRIPT_IDENTIFIER || id == GDSCRIPT_PERIOD))
		{
			// TODO: diagnostics
		}
		i = parse_node_sibling(header->src_data, i);
		id = parse_idx_to_token_id(header->src_data, i);
		if (id != GDSCRIPT_IDENTIFIER)
		{
			// TODO: DIAGNOSTICS
		}
	}
}

static void check_return_value(struct metadata_header* header, const int32_t idx)
{
	if (parse_node_num_children(header->src_data, idx) != 1)
	{
		// TODO: diagnostics
	}
	else
	{
		bitset_add(header->semantic_set, idx);
		const token_id_t id = parse_idx_to_token_id(header->src_data, parse_node_child(header->src_data, idx));
		if (!(id == GDSCRIPT_IDENTIFIER || id == GDSCRIPT_PERIOD || id == GDSCRIPT_VOID))
		{
			// TODO: diagnostics
		}
	}
}

static void check_type_specifier(struct metadata_header* header, const int32_t idx)
{
	if (parse_node_num_children(header->src_data, idx) != 1)
	{
		// TODO: diagnostics
	}
	else
	{
		bitset_add(header->semantic_set, idx);
		const token_id_t id = parse_idx_to_token_id(header->src_data, parse_node_child(header->src_data, idx));
		if (!(id == GDSCRIPT_IDENTIFIER || id == GDSCRIPT_PERIOD))
		{
			// TODO: diagnostics
		}
	}
}

static void check_func_decl(struct metadata_header* header, const int32_t idx)
{
	/* TODO */
}

static void check_parse_group(struct metadata_header* header, const int32_t idx)
{
	// first child has to be (
	// next must pass expression_p
	// mark all remaining children that are NOT ) as errors
	// last child must be & is )
	int32_t i = parse_node_child(header->src_data, idx);
	if (parse_idx_to_token_id(header->src_data, i) == GDSCRIPT_PAREN_OPEN)
	{
		i = parse_node_sibling(header->src_data, i);
	}
	else
	{
		// TODO: diagnostics
	}
	if (!expression_p(parse_idx_to_token_id(header->src_data, i)))
	{
		// TODO: diagnostic PLS
	}
	bitset_add(header->semantic_set, i);
	while ((i = parse_node_sibling(header->src_data, i)) != nil_index)
	{
		if (parse_idx_to_token_id(header->src_data, i) != GDSCRIPT_PAREN_CLOSE)
		{
			// TODO: DIAGNOSTICS
			// check regardless tho
			bitset_add(header->semantic_set, i);
		}
	}
}

static bool valid_period_expr(source_data_t const* src_data, const int32_t idx)
{
	if (parse_node_num_children(src_data, idx) == 2)
	{
		const int32_t i0 = parse_node_child(src_data, idx);
		const int32_t i1 = parse_node_sibling(src_data, i0);
		return valid_period_expr(src_data, i0) && valid_period_expr(src_data, i1);
	}
	else if (parse_idx_to_token_id(src_data, idx) == GDSCRIPT_IDENTIFIER)
	{
		return true;
	}
	else
	{
		return false;
	}
}

static inline int32_t num_annotation_params(source_data_t const* src_data, const int32_t idx)
{
	const int32_t id = parse_idx_to_token_id(src_data, idx);
	int32_t res = 0;
	if (annotation_p(id))
	{
		int32_t cursor = parse_node_child(src_data, idx);
		if (parse_idx_to_token_id(src_data, cursor) == PARSE_ANNOTATION_PARAMS)
		{
			cursor = parse_node_child(src_data, idx);
			while (cursor != 0)
			{
				const token_id_t child_id = parse_idx_to_token_id(src_data, cursor);
				if (child_id != GDSCRIPT_PAREN_OPEN && child_id != GDSCRIPT_PAREN_CLOSE)
				{
					++res;
				}
				cursor = parse_node_sibling(src_data, cursor);
			}
		}
	}
	return res;
}
