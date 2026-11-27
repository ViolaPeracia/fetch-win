#ifndef FETCH_CORE_COMMON_H
#define FETCH_CORE_COMMON_H

#include <stddef.h>
#include "src/platform/platform.h"

// Text alignments
enum v_alignment {
  V_ALIGN_TOP,
  V_ALIGN_CENTER,
  V_ALIGN_BOTTOM
};

enum h_alignment {
  H_ALIGN_LEFT,
  H_ALIGN_CENTER,
  H_ALIGN_RIGHT
};

// Returns byte length of a UTF-8 sequence from its leading byte (1..4)
int utf8_char_len(unsigned char c);

// Returns byte length of a printable UTF-8 character, or 0 if control/invalid
int printable_utf8_len(const char *p);

// Keep printable UTF-8 text and valid SGR color escapes, dropping malformed UTF-8 and other escapes
void sanitize_text(char *text);

// Accumulate a decimal digit into a non-negative escape parameter, saturating at INT_MAX
int append_escape_digit(int number, char digit);

// Shared SGR mouse escape sequence parser state and chunk parser
typedef struct {
  int dragging;
  int last_x;
  int last_y;
} sgr_mouse_state_t;

platform_input_event_t parse_sgr_input_chunk(sgr_mouse_state_t *state,
                                             const char *buf, size_t len,
                                             platform_mouse_event_t *mouse_event,
                                             size_t *consumed);

// Parse a finite float in [min, max], printing an error to stderr on failure
int parse_number(const char *option, const char *text, float min, float max,
                 float *out);

// Parse a base-10 integer in [min, max], printing an error to stderr on failure
int parse_integer(const char *option, const char *text, int min, int max,
                  int *out);

// Skip past an ANSI escape sequence (ESC [ ... letter)
// Returns number of bytes to skip, or 0 if not an escape
int skip_ansi(const char *p);

// Check if an ANSI escape is a cursor movement (not a color/SGR escape)
int is_cursor_escape(const char *p);

// Strip a trailing " (...)" documentation hint, e.g. from a config value
// like "white (red, green, yellow, ...)" -> "white". Also trims any
// trailing whitespace left after the cut.
void strip_inline_hint(char *val);

// Visible columns of a string, ignoring ANSI escapes (codepoint = 1 column)
int visible_width(const char *s);

// Copy s into p clipped to max_cols visible columns (ANSI passes through,
// max_cols < 0 = no limit). Appends a reset if the clip cut a color short.
char *emit_clipped(char *p, char *end, const char *s, int max_cols);

#endif // FETCH_CORE_COMMON_H
