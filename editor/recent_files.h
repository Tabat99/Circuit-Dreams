/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Read, update, and save the recent-design history. */
#include "settings_lock.h"

/* Compare two recent values for equality. */
static bool recent_equal(const char *a, const char *b) {
#ifdef _WIN32
  return SDL_strcasecmp(a, b) == 0;
#else
  return strcmp(a, b) == 0;
#endif
}

/* Decode a hex digit in an escaped recent-file path. */
static int recent_hex(char c) {
  const char *digits = "0123456789ABCDEF";
  const char *digit = c ? strchr(digits, c) : NULL;
  return digit ? (int)(digit - digits) : -1;
}

/* Escape percent signs and control bytes so a path always occupies one line. */
static bool recent_decode(const char *in, char out[ED_PATH_MAX]) {
  size_t used = 0;
  for (; *in && *in != '\r' && *in != '\n'; in++) {
    unsigned char c = (unsigned char)*in;
    if (c == '%') {
      int hi = recent_hex(in[1]), lo = hi < 0 ? -1 : recent_hex(in[2]);
      if (lo < 0) return false;
      c = (unsigned char)(16 * hi + lo);
      in += 2;
    }
    if (!c || used == ED_PATH_MAX - 1) return false;
    out[used++] = (char)c;
  }
  out[used] = 0;
  return used != 0;
}

/* Load the persisted recent-file entries and discard duplicates. */
static void recent_read(App *a) {
  if (!*a->recent_path) return;
  FILE *file = fopen(a->recent_path, "rb");
  if (!file) return;
  char line[3 * ED_PATH_MAX + 8], decoded[ED_PATH_MAX];
  unsigned count = 0;
  if (fgets(line, sizeof line, file) &&
      (!strcmp(line, "[Recent Files]\n") || !strcmp(line, "[Recent Files]\r\n"))) {
    for (unsigned row = 0; row < ED_RECENT_MAX && fgets(line, sizeof line, file); row++) {
      if (!strchr(line, '\n') && !feof(file)) break;
      if (strncmp(line, "File=", 5) || !recent_decode(line + 5, decoded)) continue;
      bool duplicate = false;
      for (unsigned i = 0; i < count; i++)
        duplicate |= recent_equal(a->recent_files[i], decoded);
      if (!duplicate)
        SDL_strlcpy(a->recent_files[count++], decoded, ED_PATH_MAX);
    }
    a->recent_count = count;
  }
  fclose(file);
}

/* Initialise the recent state. */
static void recent_initialize(App *a) {
  const char *leaf = design_path_leaf(a->designator_settings_path);
  size_t directory = (size_t)(leaf - a->designator_settings_path);
  if (!directory || directory + sizeof "recent.ini" > sizeof a->recent_path)
    return;
  memcpy(a->recent_path, a->designator_settings_path, directory);
  memcpy(a->recent_path + directory, "recent.ini", sizeof "recent.ini");
  recent_read(a);
}

/* Write the recent-file history by replacing its INI file atomically. */
static void recent_write(const App *a) {
  char temporary[ED_PATH_MAX + 48];
  snprintf(temporary, sizeof temporary, "%s.%llu.tmp", a->recent_path,
           (unsigned long long)SDL_GetTicksNS());
  FILE *file = fopen(temporary, "wbx");
  if (!file) return;
  bool ok = fputs("[Recent Files]\n", file) >= 0;
  for (unsigned i = 0; ok && i < a->recent_count; i++) {
    ok = fputs("File=", file) >= 0;
    for (const unsigned char *p = (const unsigned char *)a->recent_files[i]; ok && *p; p++) {
      if (*p < 32 || *p == '%')
        ok = fprintf(file, "%%%02X", (unsigned)*p) > 0;
      else
        ok = fputc(*p, file) != EOF;
    }
    ok = ok && fputc('\n', file) != EOF;
  }
  cd_finish_save(file, temporary, a->recent_path, ok);
}

/* Promote a design path in the recent list and persist the updated order. */
static void recent_remember(App *a, const char *absolute) {
  if (strlen(absolute) >= ED_PATH_MAX) return;
  EdRecoveryLock lock = settings_lock(a->recent_path);
  if (lock != ED_RECOVERY_UNLOCKED) recent_read(a);
  unsigned position = 0;
  while (position < a->recent_count && !recent_equal(a->recent_files[position], absolute))
    position++;
  if (position == a->recent_count && a->recent_count < ED_RECENT_MAX)
    a->recent_count++;
  if (position == ED_RECENT_MAX) position--;
  memmove(&a->recent_files[1], a->recent_files, position * sizeof a->recent_files[0]);
  SDL_strlcpy(a->recent_files[0], absolute, ED_PATH_MAX);
  if (lock != ED_RECOVERY_UNLOCKED) {
    recent_write(a);
    recovery_unlock(lock);
  }
}
