#include "src/config/config.h"
#include "src/core/common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _MSC_VER
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#else
#include <strings.h>
#endif
#include <ctype.h>

// Global config instance
fetch_config_t g_config = {
    .label_color = "35",
    .size_scale = 1.0f,
    .config_spin_x = -1,
    .config_spin_y = -1,
    .config_show_title = 1,
    .config_separator = "-",
    .config_depth = 1.0f,
    .config_v_alignment = V_ALIGN_TOP,
    .config_h_alignment = H_ALIGN_LEFT,
    .light_x = 0.4082f,
    .light_y = 0.8165f,
    .light_z = -0.4082f,
};

static const struct {
  const char *name;
  int id;
} field_map[] = {{"os", F_OS},
                 {"host", F_HOST},
                 {"kernel", F_KERNEL},
                 {"uptime", F_UPTIME},
                 {"packages", F_PACKAGES},
                 {"shell", F_SHELL},
                 {"display", F_DISPLAY},
                 {"wm", F_WM},
                 {"displaymanager", F_DISPLAYMANAGER},
                 {"theme", F_THEME},
                 {"icons", F_ICONS},
                 {"font", F_FONT},
                 {"cursor", F_CURSOR},
                 {"terminal", F_TERMINAL},
                 {"cpu", F_CPU},
                 {"gpu", F_GPU},
                 {"memory", F_MEMORY},
                 {"swap", F_SWAP},
                 {"disk", F_DISK},
                 {"ip", F_IP},
                 {"battery", F_BATTERY},
                 {"powerprofile", F_POWERPROFILE},
                 {"locale", F_LOCALE},
                 {"colors", F_COLORS},
                 {NULL, 0}};

int config_field_id_from_name(const char *name) {
  if (!name) return -1;
  for (int i = 0; field_map[i].name; i++) {
    if (strcasecmp(name, field_map[i].name) == 0) {
      return field_map[i].id;
    }
  }
  return -1;
}

const char *config_field_name_from_id(int id) {
  if (id < 0 || id >= F_COUNT) return NULL;
  for (int i = 0; field_map[i].name; i++) {
    if (field_map[i].id == id) {
      return field_map[i].name;
    }
  }
  return NULL;
}

void config_init_defaults(fetch_config_t *cfg) {
  if (!cfg) return;
  memset(cfg, 0, sizeof(*cfg));

  // Default order
  int defaults[] = {
      F_OS,     F_HOST,  F_KERNEL, F_UPTIME,  F_PACKAGES, F_SHELL,    F_DISPLAY,
      F_WM,     F_THEME, F_ICONS,  F_FONT,    F_CURSOR,   F_TERMINAL, F_CPU,
      F_GPU,    F_MEMORY, F_SWAP,  F_DISK,    F_IP,       F_BATTERY,  F_LOCALE,
      F_COLORS};
  cfg->field_count = sizeof(defaults) / sizeof(defaults[0]);
  for (int i = 0; i < cfg->field_count; i++) {
    cfg->field_order[i] = defaults[i];
    cfg->field_enabled[defaults[i]] = 1;
  }

  strcpy(cfg->label_color, "35"); // default magenta
  cfg->config_height = 0;
  cfg->size_scale = 1.0f;
  cfg->config_speed = 0.0f;
  cfg->config_speed_set = 0;
  cfg->config_spin_x = -1;
  cfg->config_spin_y = -1;
  cfg->config_box = 0;
  cfg->config_show_title = 1;
  cfg->config_solid_edges = 0;
  cfg->config_shading[0] = '\0';
  cfg->config_shading_mode[0] = '\0';
  strcpy(cfg->config_separator, "-");
  cfg->config_depth = 1.0f;
  cfg->depth_user_set = 0;
  cfg->config_logo_outer[0] = '\0';
  cfg->config_logo_inner[0] = '\0';
  cfg->extra_disk_count = 0;
  cfg->config_v_alignment = V_ALIGN_TOP;
  cfg->config_h_alignment = H_ALIGN_LEFT;
  cfg->light_x = 0.4082f;
  cfg->light_y = 0.8165f;
  cfg->light_z = -0.4082f;
}

static void set_config_color(const char *key, const char *value, char *out,
                             size_t size, int escape) {
  static const char *names[] = {
      "red", "green", "yellow", "blue", "magenta", "cyan", "white"};
  static const char *codes[] = {"31", "32", "33", "34", "35", "36", "37"};
  const char *code = value;
  for (int i = 0; i < 7; i++)
    if (strcmp(value, names[i]) == 0) {
      code = codes[i];
      break;
    }
  int valid = code[0] && strlen(code) < size - (escape ? 5 : 0);
  for (const char *p = code; valid && *p; p++)
    if ((*p < '0' || *p > '9') && *p != ';')
      valid = 0;
  if (!valid) {
    fprintf(stderr, "fetch: ignoring invalid %s\n", key);
    return;
  }
  snprintf(out, size, escape ? "\033[1;%sm" : "%s", code);
}

int config_parse_line(fetch_config_t *cfg, const char *raw_line) {
  if (!cfg || !raw_line) return 0;

  char buf[512];
  strncpy(buf, raw_line, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';

  int len = (int)strlen(buf);
  while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' ||
                     buf[len - 1] == ' '  || buf[len - 1] == '\t'))
    buf[--len] = '\0';
  sanitize_text(buf);

  // Skip comments and empty lines
  char *line = buf;
  while (*line == ' ' || *line == '\t')
    line++;
  if (*line == '#' || *line == '\0')
    return 0;

  // Check for key=value settings
  if (strncmp(line, "label_color=", 12) == 0) {
    char *val = line + 12;
    strip_inline_hint(val);
    set_config_color("label_color", val, cfg->label_color,
                     sizeof(cfg->label_color), 0);
    return 1;
  }

  if (strncmp(line, "height=", 7) == 0) {
    char *val = line + 7;
    strip_inline_hint(val);
    parse_integer("height", val, 1, MAX_HEIGHT, &cfg->config_height);
    return 1;
  }

  if (strncmp(line, "size=", 5) == 0) {
    char *val = line + 5;
    strip_inline_hint(val);
    parse_number("size", val, 0.5f, 5.0f, &cfg->size_scale);
    return 1;
  }

  if (strncmp(line, "speed=", 6) == 0) {
    char *val = line + 6;
    strip_inline_hint(val);
    if (parse_number("speed", val, -1000.0f, 1000.0f, &cfg->config_speed))
      cfg->config_speed_set = 1;
    return 1;
  }

  if (strncmp(line, "spin=", 5) == 0) {
    char *val = line + 5;
    strip_inline_hint(val);
    cfg->config_spin_x = (strchr(val, 'x') || strchr(val, 'X')) ? 1 : 0;
    cfg->config_spin_y = (strchr(val, 'y') || strchr(val, 'Y')) ? 1 : 0;
    return 1;
  }

  if (strncmp(line, "box=", 4) == 0) {
    char *val = line + 4;
    strip_inline_hint(val);
    cfg->config_box = (strcmp(val, "1") == 0 || strcasecmp(val, "y") == 0 ||
                       strcasecmp(val, "yes") == 0 || strcasecmp(val, "true") == 0)
                          ? 1
                          : 0;
    return 1;
  }

  if (strncmp(line, "show_title=", 11) == 0) {
    char *val = line + 11;
    strip_inline_hint(val);
    cfg->config_show_title =
        (strcmp(val, "1") == 0 || strcasecmp(val, "y") == 0 ||
         strcasecmp(val, "yes") == 0 || strcasecmp(val, "true") == 0)
            ? 1
            : 0;
    return 1;
  }

  if (strncmp(line, "solid_edges=", 12) == 0) {
    char *val = line + 12;
    strip_inline_hint(val);
    cfg->config_solid_edges =
        (strcmp(val, "1") == 0 || strcasecmp(val, "y") == 0 ||
         strcasecmp(val, "yes") == 0 || strcasecmp(val, "true") == 0)
            ? 1
            : 0;
    return 1;
  }

  if (strncmp(line, "shading=", 8) == 0) {
    char *val = line + 8; // note: no strip_inline_hint() here to allow freeform shading strings
    strncpy(cfg->config_shading, val, sizeof(cfg->config_shading) - 1);
    cfg->config_shading[sizeof(cfg->config_shading) - 1] = '\0';
    return 1;
  }

  if (strncmp(line, "shading_mode=", 13) == 0) {
    char *val = line + 13;
    strip_inline_hint(val);
    strncpy(cfg->config_shading_mode, val, sizeof(cfg->config_shading_mode) - 1);
    cfg->config_shading_mode[sizeof(cfg->config_shading_mode) - 1] = '\0';
    return 1;
  }

  if (strncmp(line, "separator=", 10) == 0) {
    char *val = line + 10; // note: no strip_inline_hint() here to allow freeform separator strings
    strncpy(cfg->config_separator, val, sizeof(cfg->config_separator) - 1);
    cfg->config_separator[sizeof(cfg->config_separator) - 1] = '\0';
    return 1;
  }

  if (strncmp(line, "depth=", 6) == 0) {
    char *val = line + 6;
    strip_inline_hint(val);
    if (parse_number("depth", val, 0.1f, 10.0f, &cfg->config_depth))
      cfg->depth_user_set = 1;
    return 1;
  }

  if (strncmp(line, "logo_outer=", 11) == 0) {
    char *val = line + 11;
    strip_inline_hint(val);
    set_config_color("logo_outer", val, cfg->config_logo_outer,
                     sizeof(cfg->config_logo_outer), 1);
    return 1;
  }

  if (strncmp(line, "logo_inner=", 11) == 0) {
    char *val = line + 11;
    strip_inline_hint(val);
    set_config_color("logo_inner", val, cfg->config_logo_inner,
                     sizeof(cfg->config_logo_inner), 1);
    return 1;
  }

  if (strncmp(line, "light=", 6) == 0) {
    char *val = line + 6;
    strip_inline_hint(val);
    if (strcmp(val, "top-left") == 0) {
      cfg->light_x = 0.41f;
      cfg->light_y = 0.82f;
      cfg->light_z = -0.41f;
    } else if (strcmp(val, "top-right") == 0) {
      cfg->light_x = -0.41f;
      cfg->light_y = 0.82f;
      cfg->light_z = -0.41f;
    } else if (strcmp(val, "top") == 0) {
      cfg->light_x = 0.0f;
      cfg->light_y = 0.89f;
      cfg->light_z = -0.45f;
    } else if (strcmp(val, "left") == 0) {
      cfg->light_x = 0.82f;
      cfg->light_y = 0.41f;
      cfg->light_z = -0.41f;
    } else if (strcmp(val, "right") == 0) {
      cfg->light_x = -0.82f;
      cfg->light_y = 0.41f;
      cfg->light_z = -0.41f;
    } else if (strcmp(val, "front") == 0) {
      cfg->light_x = 0.0f;
      cfg->light_y = 0.0f;
      cfg->light_z = -1.0f;
    } else if (strcmp(val, "bottom-left") == 0) {
      cfg->light_x = 0.41f;
      cfg->light_y = -0.82f;
      cfg->light_z = -0.41f;
    } else if (strcmp(val, "bottom-right") == 0) {
      cfg->light_x = -0.41f;
      cfg->light_y = -0.82f;
      cfg->light_z = -0.41f;
    }
    return 1;
  }

  // disk=/path — add extra mount point
  if (strncasecmp(line, "disk=", 5) == 0) {
    char *path = line + 5; // note: no strip_inline_hint() here to allow spaces in path
    if (*path && cfg->extra_disk_count < MAX_EXTRA_DISKS) {
      strncpy(cfg->extra_disks[cfg->extra_disk_count], path,
              sizeof(cfg->extra_disks[0]) - 1);
      cfg->extra_disks[cfg->extra_disk_count][sizeof(cfg->extra_disks[0]) - 1] = '\0';
      cfg->extra_disk_count++;
    }
    // also enable disk field if not already
    if (!cfg->field_enabled[F_DISK] && cfg->field_count < MAX_FIELDS) {
      cfg->field_enabled[F_DISK] = 1;
      cfg->field_order[cfg->field_count++] = F_DISK;
    }
    return 1;
  }

  if (strncmp(line, "v_alignment=", 12) == 0) {
    char *val = line + 12;
    strip_inline_hint(val);
    if (strcmp(val, "top") == 0) {
      cfg->config_v_alignment = V_ALIGN_TOP;
    } else if (strcmp(val, "center") == 0) {
      cfg->config_v_alignment = V_ALIGN_CENTER;
    } else if (strcmp(val, "bottom") == 0) {
      cfg->config_v_alignment = V_ALIGN_BOTTOM;
    }
    return 1;
  }

  if (strncmp(line, "h_alignment=", 12) == 0) {
    char *val = line + 12;
    strip_inline_hint(val);
    if (strcmp(val, "left") == 0) {
      cfg->config_h_alignment = H_ALIGN_LEFT;
    } else if (strcmp(val, "center") == 0) {
      cfg->config_h_alignment = H_ALIGN_CENTER;
    } else if (strcmp(val, "right") == 0) {
      cfg->config_h_alignment = H_ALIGN_RIGHT;
    }
    return 1;
  }

  // Separator: a line of dashes
  if (strcmp(line, "---") == 0) {
    if (cfg->field_count < MAX_FIELDS)
      cfg->field_order[cfg->field_count++] = F_SEPARATOR;
    return 1;
  }

  // Custom static field: custom_Label=value
  if (strncmp(line, "custom_", 7) == 0) {
    char *eq = strchr(line + 7, '=');
    if (eq && eq > line + 7 && cfg->custom_count < MAX_CUSTOM &&
        cfg->field_count < MAX_FIELDS) {
      int llen = (int)(eq - (line + 7));
      if (llen > (int)sizeof(cfg->custom_label[0]) - 1)
        llen = (int)sizeof(cfg->custom_label[0]) - 1;
      memcpy(cfg->custom_label[cfg->custom_count], line + 7, llen);
      cfg->custom_label[cfg->custom_count][llen] = '\0';
      strncpy(cfg->custom_value[cfg->custom_count], eq + 1,
              sizeof(cfg->custom_value[0]) - 1);
      cfg->custom_value[cfg->custom_count][sizeof(cfg->custom_value[0]) - 1] = '\0';
      cfg->field_order[cfg->field_count++] = F_CUSTOM_BASE + cfg->custom_count;
      cfg->custom_count++;
      return 1;
    }
    return 0;
  }

  // Match field name
  for (int i = 0; field_map[i].name; i++) {
    if (strcasecmp(line, field_map[i].name) == 0) {
      int id = field_map[i].id;
      if (!cfg->field_enabled[id] && cfg->field_count < MAX_FIELDS) {
        cfg->field_enabled[id] = 1;
        cfg->field_order[cfg->field_count++] = id;
      }
      return 1;
    }
  }

  return 0;
}

int config_load_file(fetch_config_t *cfg, const char *path) {
  if (!cfg || !path || !path[0])
    return 0;

  FILE *fp = fopen(path, "r");
  if (!fp)
    return 0;

  // Config file exists — reset defaults, use file order
  for (int i = 0; i < F_COUNT; i++)
    cfg->field_enabled[i] = 0;
  cfg->field_count = 0;
  cfg->custom_count = 0;

  char buf[512];
  while (fgets(buf, sizeof(buf), fp)) {
    config_parse_line(cfg, buf);
  }
  fclose(fp);
  return 1;
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak)) void platform_get_config_path(char *out, size_t outsz);
#elif !defined(FETCH_NO_PLATFORM)
void platform_get_config_path(char *out, size_t outsz);
#endif

void config_get_default_path(char *out, size_t outsz) {
  if (!out || outsz == 0) return;
#if defined(__GNUC__) || defined(__clang__)
  if (platform_get_config_path) {
    platform_get_config_path(out, outsz);
    if (out[0]) return;
  }
#elif !defined(FETCH_NO_PLATFORM)
  platform_get_config_path(out, outsz);
  if (out[0]) return;
#endif
#ifdef _WIN32
  const char *appdata = getenv("APPDATA");
  if (appdata && appdata[0]) {
    snprintf(out, outsz, "%s/fetch/config", appdata);
    return;
  }
#endif
  const char *home = getenv("HOME");
  if (home && home[0]) {
    snprintf(out, outsz, "%s/.config/fetch/config", home);
    return;
  }
#ifdef _WIN32
  const char *userprofile = getenv("USERPROFILE");
  if (userprofile && userprofile[0]) {
    snprintf(out, outsz, "%s/.config/fetch/config", userprofile);
    return;
  }
#endif
  out[0] = '\0';
}
