#ifndef DIAGNOSTICS_TYPES_H
#define DIAGNOSTICS_TYPES_H

#include <stdint.h>

#define ERR_UNTERMINATED_STRING				DIAGNOSTIC_ERROR, "Unterminated string: %.*s"
#define ERR_UNKNOWN_ANNOTATION				DIAGNOSTIC_ERROR, "Unrecognized annotation: '%.*s'"
#define	ERR_LWS_USE_TABS					DIAGNOSTIC_ERROR, "Bad leading whitespace. Indent with tabs."
#define	ERR_LWS_USE_SPACES				    DIAGNOSTIC_ERROR, "Bad leading whitespace. Indent with spaces."
#define	ERR_BAD_TOPNODE						DIAGNOSTIC_ERROR, "seriously, how did this happen?"
#define	ERR_MISPLACED_ANNOTATION		    DIAGNOSTIC_ERROR, "annotation '%.*s' cannot appear here"
#define	ERR_ANNOTATION_NOT_PARAMETERIZABLE	DIAGNOSTIC_ERROR, "annotation '%.*s' cannot be parameterized"
#define	ERR_ANNOTATION_PARAM_MIN_COUNT	DIAGNOSTIC_ERROR, \
		"annotation %.*s needs at least %d parameters; %d provided!"
#define	ERR_ANNOTATION_PARAM_MAX_COUNT	DIAGNOSTIC_ERROR, \
		"annotation '%.*s' accepts at most %d parameters; %d provided!"
#define	ERR_BAD_HEADER_NODE					DIAGNOSTIC_ERROR, "seriously, how did this happen? BUT IN THE HEADER"
#define	ERR_LATE_TOOL						DIAGNOSTIC_ERROR, "@tool must appear at the very start of this script!"
#define	ERR_MULTIPLE_CLASS_NAMES			DIAGNOSTIC_ERROR, "'class_name' can only occur once per script"
#define	ERR_MULTIPLE_EXTENDS				DIAGNOSTIC_ERROR, "'extends' can only occur once per script"
#define	ERR_CLASS_NAME_IN_BODY			    DIAGNOSTIC_ERROR, "'class_name' must be at the top of the script"
#define	ERR_EXTENDS_IN_BODY					DIAGNOSTIC_ERROR, "'extends' must be at the top of the script"
#define ERR_UNEXPECTED_PREAMBLE_TOKEN		DIAGNOSTIC_ERROR,	\
		"expected @abstract, @tool, class_name, or extends. Not '%.*s'!"
#define	ERR_NO_ABSTRACT_TOOLS_ANNOTATION	DIAGNOSTIC_ERROR, "@astract cannot follow @tool"
#define	ERR_EXPECTED_CLASS_NAME				DIAGNOSTIC_ERROR, "expected class_name, not '%.*s'"
#define	ERR_NON_IDENTIFIER_CLASS_NAME		DIAGNOSTIC_ERROR,	\
		"class name must be an identifier, '.*s' is inappropriate!"
#define	ERR_UNFOLLOWED_CLASS_NAME			DIAGNOSTIC_ERROR, "class_name must be followed by an identifier"
#define	ERR_EXPECTED_EXTENDS				DIAGNOSTIC_ERROR, "expected extends, not '%.*s'"
#define	ERR_UNFOLLOWED_EXTENDS				DIAGNOSTIC_ERROR,	\
		"extends must be followed by a class identifier or a path to a class!"
#define	ERR_BAD_EXTENDS						DIAGNOSTIC_ERROR,	\
		"extends must be followed by a class identifier or a path to a class, not '%.*s'!"
#define	ERR_BAD_SUBCLASS_NAME				DIAGNOSTIC_ERROR, "subclass name must be an identifier"
#define	ERR_TOKENS_AFTER_CLASS_NAME			DIAGNOSTIC_ERROR, "no additional tokens allowed after class identifier"
#define	ERR_PERVERTED_NUMBER				DIAGNOSTIC_ERROR, "Malformed number literal: '%.*s'."
#define	ERR_MISSING_EXPONENT				DIAGNOSTIC_ERROR, "Missing exponent in number literal."
#define	ERR_PERVERTED_BINARY				DIAGNOSTIC_ERROR, "Malformed binary literal."
#define	ERR_PERVERTED_HEXADECIMAL			DIAGNOSTIC_ERROR, "Malformed hexadecimal literal."
#define	ERR_MISSING_PAREN_CLOSE				DIAGNOSTIC_ERROR, "Missing closing ')'."
#define	ERR_MISSING_BRACE_CLOSE				DIAGNOSTIC_ERROR, "Missing closing '}'."
#define	ERR_MISSING_BRACKET_CLOSE			DIAGNOSTIC_ERROR, "Missing closing ']'."
#define	ERR_TOKENS_AFTER_CONTINUATION		DIAGNOSTIC_ERROR, "Characters after line continuation!"
#define	ERR_EXTRA_PAREN_CLOSE				DIAGNOSTIC_ERROR, "Extra closing '"
#define	ERR_EXTRA_BRACE_CLOSE				DIAGNOSTIC_ERROR, "Extra closing '}'."
#define	ERR_EXTRA_BRACKET_CLOSE				DIAGNOSTIC_ERROR, "Extra closing ']'."

enum __attribute__((packed)) diagnostic_level
{
	DIAGNOSTIC_NONE = 0x00,
	DIAGNOSTIC_NOTE = 0x01,
	DIAGNOSTIC_WARN = 0x02,
	DIAGNOSTIC_ERROR = 0x04,
};


#endif /* End DIAGNOSTICS_TYPES_H */
