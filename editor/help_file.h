/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Parser for the guide's text, navigation, and illustration markup. */
#ifndef ED_HELP_FILE_H
#define ED_HELP_FILE_H
/* Bounded, SDL-independent help parser. All offsets/targets are validated
 * before display. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <math.h>
#define HF_TOKENS 8192
#define HF_SUBJECTS 64
#define HF_PAGES 256
#define HF_TAGS 512
#define HF_POOL 1048576
#define HF_POINTS 64
typedef enum {
  HF_TEXT,
  HF_BREAK,
  HF_BUTTON,
  HF_SYMBOL,
  HF_LINE,
  HF_ANCHOR
} HfKind;
typedef struct {
  HfKind kind;
  int subject, page, line, style, target, points;
  bool center;
  unsigned color;
  char *text, *name;
  float width, height, xy[HF_POINTS * 2];
} HfToken;
typedef struct {
  char *name;
  int subject, page, token;
} HfTag;
typedef struct {
  HfToken token[HF_TOKENS];
  int tokens;
  HfTag tag[HF_TAGS];
  int tags;
  char *subject[HF_SUBJECTS];
  int subjects;
  int page_subject[HF_PAGES], pages;
  char pool[HF_POOL];
  size_t used;
  int width, height;
  unsigned fg, bg;
  bool custom_window;
  char error[256];
} HelpFile;
/* Return the current article as plain text, with its original line breaks. */
static char *hf_article_text(const HelpFile *f, int page) {
  if (f->error[0] || page < 0 || page >= f->pages)
    return NULL;
  char *text = malloc(f->used + (size_t)f->tokens + 1);
  if (!text)
    return NULL;
  char *end = text;
  for (int i = 0; i < f->tokens; i++) {
    const HfToken *t = &f->token[i];
    if (t->page != page)
      continue;
    if (t->kind == HF_TEXT) {
      size_t size = strlen(t->text);
      memcpy(end, t->text, size);
      end += size;
    } else if (t->kind == HF_BREAK && end != text) {
      *end++ = '\n';
    }
  }
  while (end > text && isspace((unsigned char)end[-1]))
    --end;
  *end = 0;
  return text;
}

/* Initialise the Guide state. */
static void hf_init(HelpFile *f) {
  memset(f, 0, sizeof *f);
  f->fg = 0xd5e0ee;
  f->bg = 0x1b2837;
}
/* Store a Guide parse error with its source line number. */
static bool hf_fail(HelpFile *f, int line, const char *fmt, ...) {
  if (!f->error[0]) {
    int n = snprintf(f->error, sizeof f->error, "help.txt:%d: ", line);
    va_list args;
    va_start(args, fmt);
    vsnprintf(f->error + n, sizeof f->error - (size_t)n, fmt, args);
    va_end(args);
  }
  return false;
}
/* Copy a token string into the Guide's bounded string pool. */
static char *hf_string(HelpFile *f, const char *s, size_t n) {
  if (f->used + n + 1 > HF_POOL) {
    hf_fail(f, 0, "text exceeds 1 MiB limit");
    return NULL;
  }
  char *p = f->pool + f->used;
  memcpy(p, s, n);
  p[n] = 0;
  f->used += n + 1;
  return p;
}
/* Trim whitespace from Guide markup text. */
static char *hf_trim(char *s) {
  while (isspace((unsigned char)*s))
    s++;
  size_t n = strlen(s);
  while (n && isspace((unsigned char)s[n - 1]))
    s[--n] = 0;
  return s;
}
/* Read a six-digit colour value from the Guide. */
static bool hf_rgb(const char *s, unsigned *v) {
  if (strlen(s) != 6)
    return false;
  for (int i = 0; i < 6; i++)
    if (!isxdigit((unsigned char)s[i]))
      return false;
  *v = (unsigned)strtoul(s, NULL, 16);
  return true;
}
/* Validate a Guide link or anchor identifier. */
static bool hf_id(const char *s) {
  if (!*s)
    return false;
  for (; *s; s++)
    if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-' && *s != '.')
      return false;
  return true;
}
/* Append a token to the current Guide page. */
static HfToken *hf_add(HelpFile *f, HfKind k, int subject, int page, int line,
                       bool center, int style, unsigned color) {
  if (f->tokens == HF_TOKENS) {
    hf_fail(f, line, "too many elements (limit 8192)");
    return NULL;
  }
  HfToken *t = &f->token[f->tokens++];
  *t = (HfToken){0};
  t->kind = k;
  t->subject = subject;
  t->page = page;
  t->line = line;
  t->center = center;
  t->style = style;
  t->color = color;
  t->target = -1;
  return t;
}
/* Parse the numeric text used for the Guide. */
static bool hf_number(const char *s, float *out) {
  char *end;
  double n = strtod(s, &end);
  if (!*s || *end || !isfinite(n) || n < 0 || n > 10000)
    return false;
  *out = (float)n;
  return true;
}
/* Parse the Guide into subjects, pages, styled text, and navigation tokens. */
static bool hf_parse(HelpFile *f, const char *source) {
  hf_init(f);
  bool started = false, first = true, body = false, anchored = false;
  int subject = -1, page = -1, line = 0, style = 0, depth = 0, stack[64];
  unsigned fg = f->fg;
  const char *p = source;
  while (*p && !f->error[0]) {
    line++;
    const char *end = strchr(p, '\n');
    if (!end)
      end = p + strlen(p);
    size_t n = (size_t)(end - p);
    if (n > 16384) {
      if (!started) {
        p = *end ? end + 1 : end;
        continue;
      }
      return hf_fail(f, line, "line exceeds 16384 bytes");
    }
    char buf[16385];
    size_t out = 0;
    /* Lex comments before markup, protecting colour tags and escaped hashes. */
    for (size_t i = 0; i < n; i++) {
      if (p[i] == '\\' && i + 1 < n && (p[i + 1] == '#' || p[i + 1] == '\\')) {
        buf[out++] = p[i];
        buf[out++] = p[++i];
        continue;
      }
      if (p[i] == '#' && !(i && p[i - 1] == '<'))
        break;
      buf[out++] = p[i];
    }
    buf[out] = 0;
    p = *end ? end + 1 : end;
    char *s = hf_trim(buf);
    if (!*s)
      continue;
    if (!started) {
      if (!strcmp(s, "<start>"))
        started = true;
      continue;
    }
    if (!strncmp(s, "<window:", 8)) {
      if (!first)
        return hf_fail(f, line, "window must immediately follow start");
      char c1[16], c2[16];
      int w, h, used = 0;
      if (sscanf(s, "<window:%d:%d:%15[^:]:%15[^>]>%n", &w, &h, c1, c2,
                 &used) != 4 ||
          s[used] || w < 320 || h < 240 || w > 10000 || h > 10000 ||
          !hf_rgb(c1, &f->fg) || !hf_rgb(c2, &f->bg))
        return hf_fail(
            f, line,
            "invalid window; use width:height:RRGGBB:RRGGBB (minimum 320x240)");
      f->width = w;
      f->height = h;
      f->custom_window = true;
      fg = f->fg;
      first = false;
      continue;
    }
    first = false;
    if (!strncmp(s, "<subject>", 9)) {
      if (body)
        return hf_fail(f, line, "close body before starting another subject");
      char *title = hf_trim(s + 9);
      if (!*title || strlen(title) > 80 || f->subjects == HF_SUBJECTS)
        return hf_fail(f, line,
                       "invalid subject (maximum 64 subjects, 80 bytes each)");
      subject = f->subjects++;
      f->subject[subject] = hf_string(f, title, strlen(title));
      page = -1;
      continue;
    }
    if (!strncmp(s, "<body>", 6)) {
      if (body || subject < 0 || page >= 0)
        return hf_fail(f, line, "body needs a new subject");
      if (f->pages == HF_PAGES)
        return hf_fail(f, line, "too many pages");
      page = f->pages++;
      f->page_subject[page] = subject;
      body = true;
      anchored = false;
      style = depth = 0;
      fg = f->fg;
      /* The opening structural tag may be followed by inline markup/text. */
      s = hf_trim(s + 6);
      if (!*s)
        continue;
    }
    if (!strcmp(s, "</body>")) {
      if (!body || depth)
        return hf_fail(f, line, "unexpected body end or unclosed style");
      body = false;
      continue;
    }
    if (!body)
      return hf_fail(f, line, "expected subject or body");
    bool center = false, content = false;
    while (*s && !f->error[0]) {
      if (*s != '<') {
        char textbuf[16385];
        size_t k = 0;
        while (*s && *s != '<') {
          if (*s == '\\' && (s[1] == '#' || s[1] == '\\'))
            s++;
          textbuf[k++] = *s++;
        }
        textbuf[k] = 0;
        bool only_space = true;
        for (size_t j = 0; j < k; j++)
          if (!isspace((unsigned char)textbuf[j]))
            only_space = false;
        if (!anchored && only_space)
          continue;
        HfToken *t = hf_add(f, HF_TEXT, subject, page, line, center, style, fg);
        if (!t)
          break;
        t->text = hf_string(f, textbuf, k);
        content = true;
        anchored = true;
        continue;
      }
      char *close = strchr(s, '>');
      if (!close)
        return hf_fail(f, line, "unclosed tag");
      char tag[2048];
      size_t len = (size_t)(close - s - 1);
      if (len >= sizeof tag)
        return hf_fail(f, line, "tag too long");
      memcpy(tag, s + 1, len);
      tag[len] = 0;
      s = close + 1;
      if (!strcmp(tag, "/body")) {
        if (!body || depth)
          return hf_fail(f, line, "unexpected body end or unclosed style");
        if (*hf_trim(s))
          return hf_fail(f, line, "body end must be last on its line");
        body = false;
        break;
      }
      if (!strcmp(tag, "c")) {
        center = true;
        continue;
      }
      if (!strcmp(tag, "cr")) {
        hf_add(f, HF_BREAK, subject, page, line, center, style, fg);
        content = true;
        continue;
      }
      if (!strcmp(tag, "default")) {
        fg = f->fg;
        continue;
      }
      if (tag[0] == '#') {
        if (!hf_rgb(tag + 1, &fg))
          return hf_fail(f, line, "invalid RGB colour");
        continue;
      }
      if (!strcmp(tag, "clr")) {
        if (depth)
          return hf_fail(f, line, "close styles before clr");
        if (f->pages == HF_PAGES)
          return hf_fail(f, line, "too many pages");
        page = f->pages++;
        f->page_subject[page] = subject;
        fg = f->fg;
        style = 0;
        content = false;
        center = false;
        anchored = true;
        continue;
      }
      int bit = !strcmp(tag, "b") || !strcmp(tag, "/b")   ? 1
                : !strcmp(tag, "i") || !strcmp(tag, "/i") ? 2
                : !strcmp(tag, "u") || !strcmp(tag, "/u") ? 4
                                                          : 0;
      if (bit) {
        if (tag[0] == '/') {
          if (!depth || stack[depth - 1] != bit)
            return hf_fail(f, line, "mismatched style end");
          depth--;
          style = 0;
          for (int j = 0; j < depth; j++)
            style |= stack[j];
        } else {
          if (depth == 64)
            return hf_fail(f, line, "style nesting too deep");
          stack[depth++] = bit;
          style |= bit;
        }
        continue;
      }
      HfToken *t = NULL;
      if (!strncmp(tag, "tag:", 4)) {
        char *id = hf_trim(tag + 4);
        if (!hf_id(id))
          return hf_fail(f, line, "invalid destination name");
        for (int j = 0; j < f->tags; j++)
          if (!strcmp(f->tag[j].name, id))
            return hf_fail(f, line, "duplicate destination '%s'", id);
        if (f->tags == HF_TAGS)
          return hf_fail(f, line, "too many destinations");
        t = hf_add(f, HF_ANCHOR, subject, page, line, center, style, fg);
        if (!t)
          break;
        HfTag *dest = &f->tag[f->tags++];
        dest->name = hf_string(f, id, strlen(id));
        dest->subject = subject;
        dest->page = page;
        dest->token = f->tokens - 1;
        anchored = true;
      } else if (!strncmp(tag, "button:\"", 8)) {
        char *quote = strchr(tag + 8, '"');
        if (!quote || quote[1] != ':' || !hf_id(quote + 2))
          return hf_fail(f, line, "use button:\"Label\":destination");
        *quote = 0;
        if (!tag[8] || strlen(tag + 8) > 80)
          return hf_fail(f, line, "invalid button label");
        t = hf_add(f, HF_BUTTON, subject, anchored ? page : -1, line, center,
                   style, fg);
        if (!t)
          break;
        t->text = hf_string(f, tag + 8, strlen(tag + 8));
        t->name = hf_string(f, quote + 2, strlen(quote + 2));
        content = anchored;
      } else if (!strncmp(tag, "symbol:", 7)) {
        char *name = hf_trim(tag + 7), *sep = strchr(name, ':');
        float w = 144, h = 144;
        if (sep) {
          *sep++ = 0;
          char *sep2 = strchr(sep, ':');
          if (!sep2)
            return hf_fail(f, line, "use symbol:NAME[:width:height]");
          *sep2++ = 0;
          if (!hf_number(sep, &w) || !hf_number(sep2, &h) || w < 16 || h < 16)
            return hf_fail(f, line, "invalid symbol size");
        }
        name = hf_trim(name);
        if (!*name)
          return hf_fail(f, line, "missing symbol name");
        t = hf_add(f, HF_SYMBOL, subject, page, line, center, style, fg);
        if (!t)
          break;
        t->text = hf_string(f, name, strlen(name));
        t->width = w;
        t->height = h;
        content = true;
        anchored = true;
      } else if (!strncmp(tag, "line:", 5)) {
        t = hf_add(f, HF_LINE, subject, page, line, center, style, fg);
        if (!t)
          break;
        char *part = tag + 5, *sep = strchr(part, ':');
        if (!sep)
          return hf_fail(f, line, "line needs width and at least two points");
        *sep++ = 0;
        if (!hf_number(part, &t->width) || t->width <= 0 || t->width > 64)
          return hf_fail(f, line,
                         "line width must be greater than 0 and at most 64");
        while (sep) {
          part = sep;
          sep = strchr(part, ':');
          if (sep)
            *sep++ = 0;
          char *comma = strchr(part, ',');
          if (!comma || t->points == HF_POINTS)
            return hf_fail(f, line, "invalid line point (maximum 64)");
          *comma++ = 0;
          if (!hf_number(part, &t->xy[2 * t->points]) ||
              !hf_number(comma, &t->xy[2 * t->points + 1]))
            return hf_fail(f, line, "invalid line coordinates");
          t->points++;
        }
        if (t->points < 2)
          return hf_fail(f, line, "line needs at least two points");
        content = true;
        anchored = true;
      } else
        return hf_fail(f, line, "unknown tag <%s>", tag);
    }
    if (content && (!f->tokens || f->token[f->tokens - 1].kind != HF_BREAK))
      hf_add(f, HF_BREAK, subject, page, line, false, style, fg);
  }
  if (f->error[0])
    return false;
  if (!started || body || !f->subjects)
    return hf_fail(f, line, "missing start, subject or closing body");
  for (int j = 0; j < f->subjects; j++) {
    bool found = false;
    for (int k = 0; k < f->pages; k++)
      found |= f->page_subject[k] == j;
    if (!found)
      return hf_fail(f, line, "subject has no body");
  }
  for (int j = 0; j < f->tokens; j++)
    if (f->token[j].kind == HF_BUTTON) {
      for (int k = 0; k < f->tags; k++)
        if (!strcmp(f->token[j].name, f->tag[k].name)) {
          f->token[j].target = k;
          break;
        }
      if (f->token[j].target < 0)
        return hf_fail(f, f->token[j].line, "unknown destination '%s'",
                       f->token[j].name);
    }
  return true;
}
/* Read and parse a size-limited Guide file. */
static bool hf_load(HelpFile *f, const char *path) {
  hf_init(f);
  FILE *in = fopen(path, "rb");
  if (!in) {
    hf_init(f);
    return hf_fail(f, 0, "cannot open %s", path);
  }
  if (fseek(in, 0, SEEK_END) || ftell(in) < 0 || ftell(in) > HF_POOL) {
    fclose(in);
    hf_init(f);
    return hf_fail(f, 0, "file exceeds 1 MiB");
  }
  long size = ftell(in);
  rewind(in);
  char *source = malloc((size_t)size + 1);
  if (!source) {
    fclose(in);
    hf_init(f);
    return hf_fail(f, 0, "out of memory");
  }
  size_t got = fread(source, 1, (size_t)size, in);
  bool ok = !ferror(in) && got == (size_t)size;
  fclose(in);
  source[got] = 0;
  if (ok && memchr(source, 0, got)) {
    hf_init(f);
    hf_fail(f, 0, "embedded NUL byte");
    ok = false;
  }
  if (ok)
    ok = hf_parse(f, got >= 3 && (unsigned char)source[0] == 0xef &&
                             (unsigned char)source[1] == 0xbb &&
                             (unsigned char)source[2] == 0xbf
                         ? source + 3
                         : source);
  else if (!f->error[0]) {
    hf_init(f);
    hf_fail(f, 0, "read failed");
  }
  free(source);
  return ok;
}
#endif
