#include "src/core/common.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int parse_number(const char *option, const char *text, float min, float max,
                 float *out) {
  char *end;
  errno = 0;
  float value = strtof(text, &end);
  if (end == text || *end || errno == ERANGE || !isfinite(value) ||
      value < min || value > max) {
    fprintf(stderr, "fetch: %s requires a finite number from %g to %g (got '%s')\n",
            option, min, max, text);
    return 0;
  }
  *out = value;
  return 1;
}

int parse_integer(const char *option, const char *text, int min, int max,
                  int *out) {
  char *end;
  errno = 0;
  long value = strtol(text, &end, 10);
  if (end == text || *end || errno == ERANGE || value < min || value > max) {
    fprintf(stderr, "fetch: %s requires an integer from %d to %d (got '%s')\n",
            option, min, max, text);
    return 0;
  }
  *out = (int)value;
  return 1;
}

int utf8_char_len(unsigned char c) {
  if (c < 0x80)
    return 1;
  if ((c & 0xE0) == 0xC0)
    return 2;
  if ((c & 0xF0) == 0xE0)
    return 3;
  if ((c & 0xF8) == 0xF0)
    return 4;
  return 1; // invalid, treat as 1
}

int printable_utf8_len(const char *p) {
  unsigned char c = (unsigned char)p[0];
  if (c < 0x20 || c == 0x7f || (c >= 0x80 && c < 0xc2) || c > 0xf4)
    return 0;
  int len = utf8_char_len(c);
  for (int i = 1; i < len; i++)
    if (((unsigned char)p[i] & 0xc0) != 0x80)
      return 0;
  if (len > 1) {
    unsigned char second = (unsigned char)p[1];
    if ((c == 0xc2 && second < 0xa0) || (c == 0xe0 && second < 0xa0) ||
        (c == 0xed && second >= 0xa0) || (c == 0xf0 && second < 0x90) ||
        (c == 0xf4 && second >= 0x90))
      return 0;
  }
  return len;
}

int skip_ansi(const char *p) {
  if (p[0] != '\033' || p[1] != '[')
    return 0;
  int i = 2;
  while (p[i] && ((p[i] >= '0' && p[i] <= '9') || p[i] == ';'))
    i++;
  if (p[i])
    i++; // skip the final letter
  return i;
}

int is_cursor_escape(const char *p) {
  if (p[0] != '\033' || p[1] != '[')
    return 0;
  int i = 2;
  while (p[i] && ((p[i] >= '0' && p[i] <= '9') || p[i] == ';'))
    i++;
  return (p[i] && p[i] != 'm');
}

void sanitize_text(char *text) {
  char *out = text;
  const char *p = text;
  while (*p) {
    int a = skip_ansi(p);
    int len = a && p[a - 1] == 'm' ? a : printable_utf8_len(p);
    if (!len) {
      p++;
      continue;
    }
    memmove(out, p, (size_t)len);
    out += len;
    p += len;
  }
  *out = '\0';
}

int append_escape_digit(int number, char digit) {
  int value = digit - '0';
  return number > (INT_MAX - value) / 10 ? INT_MAX : number * 10 + value;
}

platform_input_event_t parse_sgr_input_chunk(sgr_mouse_state_t *state,
                                             const char *buf, size_t len,
                                             platform_mouse_event_t *mouse_event,
                                             size_t *consumed) {
  if (consumed) *consumed = 0;
  if (!state || !buf || len == 0) return INPUT_NONE;

  /* Any non-escape character is treated as an exit keypress */
  if (buf[0] != '\033') {
    if (consumed) *consumed = 1;
    return INPUT_EXIT_KEY;
  }

  /* Must have at least "\033[<" (3 bytes) to be an SGR mouse sequence */
  if (len < 3) {
    return INPUT_NONE; /* Incomplete sequence */
  }

  if (buf[1] == '[' && buf[2] == '<') {
    size_t j = 3;
    int btn = 0, mx = 0, my = 0;

    while (j < len && buf[j] >= '0' && buf[j] <= '9') {
      btn = append_escape_digit(btn, buf[j++]);
    }
    if (j >= len) return INPUT_NONE;
    if (buf[j] == ';') j++;

    while (j < len && buf[j] >= '0' && buf[j] <= '9') {
      mx = append_escape_digit(mx, buf[j++]);
    }
    if (j >= len) return INPUT_NONE;
    if (buf[j] == ';') j++;

    while (j < len && buf[j] >= '0' && buf[j] <= '9') {
      my = append_escape_digit(my, buf[j++]);
    }
    if (j >= len) return INPUT_NONE;

    char trail = buf[j++];
    if (trail != 'M' && trail != 'm') {
      if (consumed) *consumed = j;
      return INPUT_NONE;
    }

    if (consumed) *consumed = j;

    if (btn == 0 && trail == 'M') {
      state->dragging = 1;
      state->last_x = mx;
      state->last_y = my;
      if (mouse_event) {
        mouse_event->btn = 0;
        mouse_event->x = mx;
        mouse_event->y = my;
        mouse_event->dx = 0;
        mouse_event->dy = 0;
      }
      return INPUT_NONE;
    } else if (btn == 32 && trail == 'M' && state->dragging) {
      int dx = mx - state->last_x;
      int dy = my - state->last_y;
      state->last_x = mx;
      state->last_y = my;
      if (mouse_event) {
        mouse_event->btn = 32;
        mouse_event->x = mx;
        mouse_event->y = my;
        mouse_event->dx = dx;
        mouse_event->dy = dy;
      }
      return INPUT_MOUSE_DRAG;
    } else if (btn == 0 && trail == 'm') {
      state->dragging = 0;
      if (mouse_event) {
        mouse_event->btn = 0;
        mouse_event->x = mx;
        mouse_event->y = my;
        mouse_event->dx = 0;
        mouse_event->dy = 0;
      }
      return INPUT_MOUSE_UP;
    }
    return INPUT_NONE;
  }

  /* Unrecognized escape sequence - skip past terminal letter */
  size_t i = 1;
  if (len > 1 && buf[1] == '[') {
    i = 2;
    while (i < len && (buf[i] < 0x40 || buf[i] > 0x7E)) i++;
    if (i < len) i++;
  } else {
    while (i < len && buf[i] < 0x40) i++;
    if (i < len) i++;
  }
  if (consumed) *consumed = i;
  return INPUT_NONE;
}

void strip_inline_hint(char *val) {
  char *paren = strstr(val, " (");
  if (paren)
    *paren = '\0';
  int len = (int)strlen(val);
  while (len > 0 && (val[len - 1] == ' ' || val[len - 1] == '\t')) {
    val[len - 1] = '\0';
    len--;
  }
}

int visible_width(const char *s) {
  int w = 0;
  while (*s) {
    int a = skip_ansi(s);
    if (a) {
      s += a;
      continue;
    }
    int len = utf8_char_len((unsigned char)*s);
    while (len > 0 && *s) {
      s++;
      len--;
    }
    w++;
  }
  return w;
}

char *emit_clipped(char *p, char *end, const char *s, int max_cols) {
  // first pass: measure visible width to know if we need to clip
  int total_w = visible_width(s);
  int need_clip = (max_cols >= 0 && total_w > max_cols);
  int limit = max_cols;
  if (need_clip && max_cols >= 6)
    limit = max_cols - 3; // leave room for "..."

  int w = 0, had_ansi = 0;
  while (*s && p + 8 < end) {
    int a = skip_ansi(s);
    if (a) {
      if (p + a + 8 >= end)
        break;
      memcpy(p, s, a);
      p += a;
      s += a;
      had_ansi = 1;
      continue;
    }
    if (limit >= 0 && w >= limit)
      break;
    int len = utf8_char_len((unsigned char)*s);
    int actual = 0;
    while (actual < len && s[actual])
      actual++;
    memcpy(p, s, actual);
    p += actual;
    s += actual;
    w++;
  }
  if (need_clip && max_cols >= 6 && p + 3 < end) {
    memcpy(p, "...", 3);
    p += 3;
  }
  if (had_ansi && need_clip && p + 4 < end) {
    memcpy(p, "\033[0m", 4);
    p += 4;
  }
  return p;
}
