#ifndef TOKEN_PREDICATES
#define TOKEN_PREDICATES

#include <stdint.h>
#include "token_ids_types.h"

static inline uint8_t real_token_p(const token_id_t id)
{
	return TOKEN_START < id && id <= TOKEN_END;
}

static inline uint8_t header_p(const token_id_t id)
{
	return GDSCRIPT_CLASS_NAME == id || GDSCRIPT_EXTENDS == id ||
		GDSCRIPT_TOOL == id || GDSCRIPT_ABSTRACT == id;
}

static inline uint8_t assignment_p(const token_id_t id)
{
	return GDSCRIPT_ASSIGNMENT_POWER <= id && id <= GDSCRIPT_ASSIGNMENT;
}

static inline uint8_t binary_operator_p(const token_id_t id)
{
	return (GDSCRIPT_OP_IS <= id && id <= GDSCRIPT_OP_GREATER_THAN) ||
		id == GDSCRIPT_COLON;
}

static inline uint8_t unary_operator_p(const token_id_t id)
{
	return GDSCRIPT_OP_NOT <= id && id <= GDSCRIPT_OP_BOOL_NOT;
}

static inline uint8_t identifier_or_literal_p(const token_id_t id)
{
	return id == GDSCRIPT_IDENTIFIER || id == GDSCRIPT_PERIOD ||
		(GDSCRIPT_NULL <= id && id <= GDSCRIPT_NAN) ||
		(GDSCRIPT_INTEGER <= id && id <= GDSCRIPT_NODE_PATH);
}

static inline uint8_t identifier_p(const token_id_t id)
{
	return id == GDSCRIPT_IDENTIFIER || id == GDSCRIPT_PERIOD || id == GDSCRIPT_NODE_PATH;
}

static inline uint8_t annotation_p(const token_id_t id)
{
	return GDSCRIPT_ABSTRACT <= id && id <= GDSCRIPT_WARNING_IGNORE;
}

static inline uint8_t operator_arg_p(const token_id_t id)
{
	return identifier_or_literal_p(id) || id == GDSCRIPT_PERIOD || (PARSE_TERNARY <= id && id <= PARSE_INDEXED_ARRAY);
}

static inline uint8_t expression_p(const token_id_t id)
{
	return operator_arg_p(id) || (GDSCRIPT_OP_BITWISE_NOT <= id && id <= GDSCRIPT_OP_BOOL_NOT) ||
		(GDSCRIPT_OP_IS <= id && id <= GDSCRIPT_OP_GREATER_THAN);
}

/* static inline uint8_t context_p(const token_id_t id) */
/* { */
/* 	return id == PARSE_ANNOTATION_PARAMS || id == PARSE_FUNC_SIG || */
/* 		id == GDSCRIPT_CLASS || */
/* 		id == GDSCRIPT_FUNC || id == PARSE_LAMBDA || */
/* 		id == GDSCRIPT_STATIC || id == GDSCRIPT_VAR || id == GDSCRIPT_CONST || */
/* 		id == GDSCRIPT_IF || id == GDSCRIPT_ELIF || id == GDSCRIPT_ELSE || */
/* 		id == GDSCRIPT_FOR || id == GDSCRIPT_WHILE || id == GDSCRIPT_MATCH; */
/* } */


#endif /* End TOKEN_PREDICATES */
