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

#define nil_index (0)

struct metadata_header
{
	source_data_t* src_data;
	struct bitset* forward_set;
	struct bitset* semantic_set;
};

enum iteration_dir
{
	ITERATION_END = 0x00,
	TO_CHILD,
	TO_SIBLING,
	TO_NEXT_PREDECESSOR,
};

static_assert(sizeof(struct metadata_header) % sizeof(int32_t) == 0, "ERROR: sizeof(struct metadata_header) must be divisible by 32 because of degenerate memes");

// NOTE: passing in ptrs to index because it also doubles as the offset - 1 to metadata_header
static void check_parse_header(int32_t* idx_ptr, struct thread_context* ctx);
static void header_fsm_step(uint32_t* state, int32_t* index, struct metadata_header const* header);
static void check_node(int32_t* idx_ptr, struct thread_context* ctx);
static void check_line(struct metadata_header* header, const int32_t idx);

static void check_annotation_tool(uint8_t* header_flags, struct metadata_header* header, const int32_t tool_idx);
static void check_annotation_abstract(uint8_t* header_flags, struct metadata_header* header, const int32_t tool_idx);
static void check_annotation(struct metadata_header* header, const int32_t idx);

static void check_unary_operation(struct metadata_header* header, const int32_t idx);
static void check_binary_operation(struct metadata_header* header, const int32_t idx);
static void check_period_expression(struct metadata_header* header, const int32_t idx);
static void check_return_value(struct metadata_header* header, const int32_t idx);
static void check_type_specifier(struct metadata_header* header, const int32_t idx);

static void check_func_call(struct metadata_header* header, const int32_t idx);
static void check_func_decl(struct metadata_header* header, const int32_t idx);

static void check_parse_group(struct metadata_header* header, const int32_t idx);
static void check_parse_array(struct metadata_header* header, const int32_t idx);


void syntax_check(struct bitset* forward_set, struct bitset* semantic_set, source_data_t* src_data)
{
	arena_t* workpad = workpad_checkout(sizeof(struct metadata_header) + src_data->num_parse_nodes * sizeof(int32_t) + 32);
	arena_align2(workpad, 32);
	struct metadata_header* header = arena_alloc(workpad, sizeof *header);
	*header = (struct metadata_header)
	{
		.src_data = src_data,
		.forward_set = forward_set,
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

enum
{
	HEADER_FSM_INIT = 0,
};

static void check_parse_header(int32_t* idx_ptr, struct thread_context* ctx)
{
	const int32_t idx = *idx_ptr;
	struct metadata_header* header = ((struct metadata_header*)(idx_ptr - idx)) - 1;
	source_data_t* src_data = header->src_data;
	int32_t cursor = parse_node_child(src_data, idx);
	uint32_t state = HEADER_FSM_INIT;
	while(cursor != 0)
	{
		header_fsm_step(&state, &cursor, header);
		parse_node_traverse(&cursor, src_data, idx);
	}
}

static void header_fsm_step(uint32_t* state, int32_t* index, struct metadata_header const* header)
{
	const token_id_t id = header->src_data->token_ids[index];
	if (id == GDSCRIPT_LINE_END || id == GDSCRIPT_SEMICOLON)
	{
		return;
	}

}


static void check_annotation_abstract(uint8_t* header_flags, struct metadata_header* header, const int32_t tool_idx)
{
	/* TODO */
}


static void check_annotation(struct metadata_header* header, const int32_t idx)
{
	/* TODO */
}


static void check_node(int32_t* idx_ptr, struct thread_context* ctx)
{
	const int32_t idx = *idx_ptr;
	struct metadata_header* header = ((struct metadata_header*)(idx_ptr - idx)) - 1;
	source_data_t* src_data = header->src_data;
	#define diagnostic(A)  \
		stdout_diagnostic(src_data, parse_idx_to_token_offset(src_data, idx), parse_idx_to_token_len(src_data, idx), __FILE__, __LINE__, A)
	#define CHECK_LIST \
		X(GDSCRIPT_EXPORT_CATEGORY ... GDSCRIPT_WARNING_IGNORE, check_annotation(header, idx)) \
		X(GDSCRIPT_OP_IS ... GDSCRIPT_OP_GREATER_THAN, check_binary_operation(header, idx)) \
		X(GDSCRIPT_OP_NOT ... GDSCRIPT_OP_BOOL_NOT, check_unary_operation(header, idx)) \
		X(GDSCRIPT_PERIOD, check_period_expression(header, idx))	\
		X(PARSE_GROUP, check_parse_group(header, idx))				\
		X(GDSCRIPT_LINE_END, check_line(header, idx))				\
		X(GDSCRIPT_SEMICOLON, check_line(header, idx))				\
		X(GDSCRIPT_TOOL, diagnostic(ERR_LATE_TOOL))					\
		X(GDSCRIPT_UNKNOWN_ANNOTATION, diagnostic(ERR_UNKNOWN_ANNOTATION))
	switch (parse_idx_to_token_id(header->src_data, idx))
	{
	#define X(A, ...) case A: do { __VA_ARGS__; } while (0); break;
		CHECK_LIST
	#undef X
	case GDSCRIPT_ABSTRACT:
		// TODO: force certain check
		break;
	default: /* lol. lmao even. */;
		// annotation params handled by their specific annotations
		;
	}
	#undef diagnostic
}

static void check_line(struct metadata_header* header, const int32_t idx)
{
	int32_t i = 0;
	// TODO: syntax check based on context (i.e. in function, var get/set, top-class, subclass, etc.)
	const source_data_t* src_data = header->src_data;
	while (parse_node_iterate_children(&i, header->src_data, idx))
	{
		const token_id_t id = parse_idx_to_token_id(src_data, i);
		// TODO: STATIC HANDLING
		if (annotation_p(id))
		{
			break;
		}
		// NOTE: just skip semicolons nbd
		else if (id == GDSCRIPT_STATIC)
		{
			// TODO static path
		}
		else if (id == GDSCRIPT_FUNC)
		{
			check_func_decl(header, i);
		}
	}
	// annotation(s)
	/* TODO */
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
