/* orguli - a small markdown to html converter. MIT license, see LICENSE. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>

#define MAX_DEPTH   16   /* max nesting of lists and quotes */
#define MAX_INLINE  16   /* max nesting of inline emphasis */
#define NAMEBUF_SIZE 1024

char *help_string =
  "usage: orguli [OPTION]... [doc.md|-] [style.css] > output.html\n"
  "\n"
  "Reads markdown from doc.md (or stdin) and writes a complete html document\n"
  "to stdout. The built-in stylesheet is used unless style.css is given.\n"
  "\n"
  "Options:\n"
  "  -b, --bare         output only a <style> and a <div>, to embed in another page\n"
  "  -l, --links        don't embed ![images](path) and files, link to them\n"
  "  -n, --no-style     do not output any <style>\n"
  "  -c, --css          print the built-in stylesheet and exit\n"
  "  -h, --help         display this help and exit\n";

/* opens embedded images (data: urls, which browsers won't navigate to) in a
   new tab, by turning them into blob: urls when their link is clicked.
   ctrl/middle click still follow the link to the original file */
char *embed_script =
  "<script>\n"
  "document.addEventListener('click', function (e) {\n"
  "  var a = e.target.closest && e.target.closest('a.embedded');\n"
  "  var img = a && a.querySelector('img');\n"
  "  if (!img || e.button || e.ctrlKey || e.metaKey || e.shiftKey) return;\n"
  "  var s = img.src, comma = s.indexOf(','), bin = atob(s.slice(comma + 1));\n"
  "  var bytes = new Uint8Array(bin.length);\n"
  "  for (var i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);\n"
  "  var type = s.slice(5, s.indexOf(';'));\n"
  "  window.open(URL.createObjectURL(new Blob([bytes], { type: type })));\n"
  "  e.preventDefault();\n"
  "});\n"
  "</script>\n";

char *default_css =
  "body.markdown-body{font-family:\"Open Sans\", Arial;margin:10px auto;max-width:1024px;padding:20px 30px}\n"
  "div.markdown-body{max-width:1024px}\n"
  ".markdown-body{font-size:18px;line-height:1.6;display:flow-root}\n"
  ".markdown-body>*:first-child{margin-top:0 !important}\n"
  ".markdown-body>*:last-child{margin-bottom:0 !important}\n"
  ".markdown-body a.absent{color:#c00}\n"
  ".markdown-body h1,.markdown-body h2,.markdown-body h3,.markdown-body h4,.markdown-body h5,.markdown-body h6{margin:20px 0 10px;padding:0;font-weight:bold;-webkit-font-smoothing:antialiased;cursor:text;position:relative}\n"
  "div#cgit .markdown-body h1 a.toclink,div#cgit .markdown-body h2 a.toclink,div#cgit .markdown-body h3 a.toclink,div#cgit .markdown-body h4 a.toclink,div#cgit .markdown-body h5 a.toclink,div#cgit .markdown-body h6 a.toclink{color:black}\n"
  ".markdown-body h1 tt,.markdown-body h1 code,.markdown-body h2 tt,.markdown-body h2 code,.markdown-body h3 tt,.markdown-body h3 code,.markdown-body h4 tt,.markdown-body h4 code,.markdown-body h5 tt,.markdown-body h5 code,.markdown-body h6 tt,.markdown-body h6 code{font-size:inherit}\n"
  ".markdown-body h1{font-size:33px;border-bottom:1px solid #ccc;color:#000}\n"
  ".markdown-body h2{font-size:27px;border-bottom:1px solid #ccc;color:#000}\n"
  ".markdown-body h3{font-size:24px}\n"
  ".markdown-body h4{font-size:20px}\n"
  ".markdown-body h5{font-size:18px}\n"
  ".markdown-body h6{color:#777;font-size:16px}\n"
  ".markdown-body p,.markdown-body blockquote,.markdown-body ul,.markdown-body ol,.markdown-body dl,.markdown-body table,.markdown-body pre{margin:15px 0}\n"
  ".markdown-body hr{background-color:#ccc;border:0 none;color:#ccc;height:1px;padding:0}\n"
  ".markdown-body hr.thick{height:4px}\n"
  ".markdown-body>h2:first-child,.markdown-body>h1:first-child,.markdown-body>h1:first-child+h2,.markdown-body>h3:first-child,.markdown-body>h4:first-child,.markdown-body>h5:first-child,.markdown-body>h6:first-child{margin-top:0;padding-top:0}\n"
  ".markdown-body a:first-child h1,.markdown-body a:first-child h2,.markdown-body a:first-child h3,.markdown-body a:first-child h4,.markdown-body a:first-child h5,.markdown-body a:first-child h6{margin-top:0;padding-top:0}\n"
  ".markdown-body h1+p,.markdown-body h2+p,.markdown-body h3+p,.markdown-body h4+p,.markdown-body h5+p,.markdown-body h6+p{margin-top:0}\n"
  ".markdown-body li p.first{display:inline-block}\n"
  ".markdown-body ul,.markdown-body ol{padding-left:30px}\n"
  ".markdown-body ul.no-list,.markdown-body ol.no-list{list-style-type:none;padding:0}\n"
  ".markdown-body ul li>:first-child,.markdown-body ul li ul:first-of-type,.markdown-body ul li ol:first-of-type,.markdown-body ol li>:first-child,.markdown-body ol li ul:first-of-type,.markdown-body ol li ol:first-of-type{margin-top:0px}\n"
  ".markdown-body ul li p:last-of-type,.markdown-body ol li p:last-of-type{margin-bottom:0}\n"
  ".markdown-body ul ul,.markdown-body ul ol,.markdown-body ol ol,.markdown-body ol ul{margin-bottom:0}\n"
  ".markdown-body dl{padding:0}\n"
  ".markdown-body dl dt{font-size:14px;font-weight:bold;font-style:italic;padding:0;margin:15px 0 5px}\n"
  ".markdown-body dl dt:first-child{padding:0}\n"
  ".markdown-body dl dt>:first-child{margin-top:0px}\n"
  ".markdown-body dl dt>:last-child{margin-bottom:0px}\n"
  ".markdown-body dl dd{margin:0 0 15px;padding:0 15px}\n"
  ".markdown-body dl dd>:first-child{margin-top:0px}\n"
  ".markdown-body dl dd>:last-child{margin-bottom:0px}\n"
  ".markdown-body blockquote{border-left:4px solid #DDD;padding:0 15px;color:#777}\n"
  ".markdown-body blockquote>:first-child{margin-top:0px}\n"
  ".markdown-body blockquote>:last-child{margin-bottom:0px}\n"
  ".markdown-body a.anchor{position:absolute;top:0;bottom:0;left:-0.8em;width:0.8em;color:#999;font-weight:normal;text-decoration:none;opacity:0;transition:opacity .1s .3s}\n"
  ".markdown-body h1:hover a.anchor,.markdown-body h2:hover a.anchor,.markdown-body h3:hover a.anchor,.markdown-body h4:hover a.anchor,.markdown-body h5:hover a.anchor,.markdown-body h6:hover a.anchor,.markdown-body a.anchor:hover,.markdown-body a.anchor:focus{opacity:1;transition-delay:0s}\n"
  ".markdown-body a.anchor:hover{color:#4183c4}\n"
  ".markdown-body li.task-list-item{list-style-type:none}\n"
  ".markdown-body li.task-list-item>input{margin:0 0.4em 0 -1.4em;vertical-align:middle}\n"
  ".markdown-body table{border-collapse:collapse;display:block;width:max-content;max-width:100%;overflow:auto}\n"
  ".markdown-body table th{font-weight:bold}\n"
  ".markdown-body table th,.markdown-body table td{border:1px solid #ccc;padding:6px 13px}\n"
  ".markdown-body table tr{border-top:1px solid #ccc;background-color:#fff}\n"
  ".markdown-body table tr:nth-child(2n){background-color:#f8f8f8}\n"
  ".markdown-body img{max-width:820px;-moz-box-sizing:border-box;box-sizing:border-box}\n"
  "@media screen and (max-width: 900px){.markdown-body img{max-width:100%;}}\n"
  ".markdown-body span.frame{display:block;overflow:hidden}\n"
  ".markdown-body span.frame>span{border:1px solid #ddd;display:block;float:left;overflow:hidden;margin:13px 0 0;padding:7px;width:auto}\n"
  ".markdown-body span.frame span img{display:block;float:left}\n"
  ".markdown-body span.frame span span{clear:both;color:#333;display:block;padding:5px 0 0}\n"
  ".markdown-body span.align-center{display:block;overflow:hidden;clear:both}\n"
  ".markdown-body span.align-center>span{display:block;overflow:hidden;margin:13px auto 0;text-align:center}\n"
  ".markdown-body span.align-center span img{margin:0 auto;text-align:center}\n"
  ".markdown-body span.align-right{display:block;overflow:hidden;clear:both}\n"
  ".markdown-body span.align-right>span{display:block;overflow:hidden;margin:13px 0 0;text-align:right}\n"
  ".markdown-body span.align-right span img{margin:0;text-align:right}\n"
  ".markdown-body span.float-left{display:block;margin-right:13px;overflow:hidden;float:left}\n"
  ".markdown-body span.float-left span{margin:13px 0 0}\n"
  ".markdown-body span.float-right{display:block;margin-left:13px;overflow:hidden;float:right}\n"
  ".markdown-body span.float-right>span{display:block;overflow:hidden;margin:13px auto 0;text-align:right}\n"
  ".markdown-body code{font-size:14.5px;margin:0 2px;padding:2px 5px;background-color:#f6f6f6;border:1px solid #dadada;border-radius:3px;font-family:monospace}\n"
  ".markdown-body pre>code{font-size:14.5px;margin:0;padding:0;background-color:transparent;border:none;white-space:pre}\n"
  ".markdown-body pre{font-family:monospace;font-size:17px;line-height:1.45;padding:6px 10px;background-color:#f8f8f8;border:1px solid #ccc;border-radius:3px;white-space:pre;overflow:auto}\n"
  ".markdown-body kbd{padding:2px 5px;font-size:80%;background-color:white;border-radius:4px;border:1px solid #333;box-shadow:1px 2px #333}\n"
  ;

/*** output helpers ***/

/* output goes to stdout, or into a buffer while one is set as the sink */
struct buf { char *s; size_t n, cap; };
struct buf *sink = NULL;

void buf_add(struct buf *b, const char *s, size_t n) {
  if (b->n + n + 1 > b->cap) {
    while (b->n + n + 1 > b->cap) b->cap = b->cap ? b->cap * 2 : 256;
    b->s = realloc(b->s, b->cap);
    if (!b->s) { fputs("error: out of memory\n", stderr); exit(1); }
  }
  memcpy(b->s + b->n, s, n);
  b->n += n;
  b->s[b->n] = '\0';
}

void out_n(const char *s, size_t n) {
  if (sink) buf_add(sink, s, n);
  else fwrite(s, 1, n, stdout);
}
void out_s(const char *s) { out_n(s, strlen(s)); }
void out_c(int c) { char ch = (char)c; out_n(&ch, 1); }
void out_f(const char *fmt, ...) {
  char tmp[2048];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);
  if (n > 0) out_n(tmp, (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1);
}

void esc(int c) {
  switch (c) {
    case '<': out_s("&lt;");  break;
    case '>': out_s("&gt;");  break;
    case '&': out_s("&amp;"); break;
    default:  out_c(c);       break;
  }
}

/* writes [s, end) for use inside a double-quoted attribute */
void write_attr(char *s, char *end) {
  for (; s < end; s++) {
    if (*s == '"') out_s("&quot;");
    else if (*s == '<') out_s("&lt;");
    else out_c(*s);
  }
}

void write_fp(FILE *in) {
  int c;
  while ((c = fgetc(in)) != EOF) out_c(c);
}

void write_b64_fp(FILE *in) {
  char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  unsigned char b[3];
  size_t n;
  while ((n = fread(b, 1, 3, in)) > 0) {
    if (n < 3) b[2] = 0;
    if (n < 2) b[1] = 0;
    unsigned x = (b[0] << 16) | (b[1] << 8) | b[2];
    out_c(        t[(x >> 18) & 0x3f]);
    out_c(        t[(x >> 12) & 0x3f]);
    out_c(n > 1 ? t[(x >>  6) & 0x3f] : '=');
    out_c(n > 2 ? t[(x >>  0) & 0x3f] : '=');
  }
}

/* return 1 if str ends with pat (case-insensitive), 0 otherwise */
int strend(char *str, char *pat) {
  size_t sl = strlen(str), pl = strlen(pat);
  if (sl < pl) return 0;
  str += sl - pl;
  while (*pat && tolower((unsigned char)*str) == *pat) { str++; pat++; }
  return !*pat;
}

int is_space(char c) { return c == ' ' || c == '\t' || c == '\0'; }
int is_alnum(char c) { return isalnum((unsigned char)c); }

/*** inline state ***/

char *next_line = "";   /* one-line lookahead, used to find closing delimiters */
int code_ticks = 0;     /* length of the backtick run that opened a code span */
int in_link = 0;
int links_only = 0;     /* -l: ![](path) is a plain <img>, nothing is embedded */
char *base_dir = "";    /* directory of the input file, for relative paths */
int embedded_images = 0; /* any written? then embed_script is needed */
char *istack[MAX_INLINE]; /* open emphasis delimiters, innermost last */
int idepth = 0;
int ibase = 0;          /* delimiters below this (opened outside a link) can't close */
int in_cell = 0;        /* inside a table cell, where \\| is always a pipe */

char *tag_of(char *d) {
  if (!strcmp(d, "~~")) return "del";
  return d[1] ? "strong" : "em"; /* "**", "__" : "*", "_" */
}

int find_inline(char *d) {
  for (int i = ibase; i < idepth; i++)
    if (!strcmp(istack[i], d)) return i;
  return -1;
}

/* opens d, or closes it if it is open (closing and reopening anything
   opened after it, so tags are always properly nested) */
void toggle(char *d) {
  int i = find_inline(d);
  if (i < 0) {
    if (idepth == MAX_INLINE) { out_s(d); return; }
    istack[idepth++] = d;
    out_f("<%s>", tag_of(d));
    return;
  }
  for (int j = idepth - 1; j >= i; j--) out_f("</%s>", tag_of(istack[j]));
  for (int j = i + 1; j < idepth; j++) {
    out_f("<%s>", tag_of(istack[j]));
    istack[j - 1] = istack[j];
  }
  idepth--;
}

void close_inlines(void) {
  if (code_ticks) { out_s("</code>"); code_ticks = 0; }
  while (idepth > 0) out_f("</%s>", tag_of(istack[--idepth]));
}

/* can delimiter d close at position p, given the chars around it? */
int can_close(char *d, char before, char after) {
  return !is_space(before) && (d[0] != '_' || !is_alnum(after));
}

/* is there a closing d in [p, end) or in the next line? */
int has_closer(char *d, char *p, char *end) {
  size_t n = strlen(d);
  for (int pass = 0; pass < 2; pass++) {
    char *s = p;
    for (; s < end; s++) {
      if (*s == '\\' && s + 1 < end) { s++; continue; }
      if (!strncmp(s, d, n) && s > p &&
          can_close(d, s[-1], s + n < end ? s[n] : '\0'))
        return 1;
    }
    p = next_line;
    end = next_line + strlen(next_line);
  }
  return 0;
}

int has_ticks(int n, char *p, char *end) {
  for (int pass = 0; pass < 2; pass++) {
    while (p < end) {
      int k = 0;
      while (p < end && *p == '`') { p++; k++; }
      if (k == n) return 1;
      if (!k) p++;
    }
    p = next_line;
    end = next_line + strlen(next_line);
  }
  return 0;
}

/* p points at open; returns pointer to the matching close or NULL */
char *match(char *p, char *end, char open, char close) {
  int depth = 0;
  for (; p < end; p++) {
    if (*p == '\\') { p++; continue; }
    if (*p == open) depth++;
    else if (*p == close && --depth == 0) return p;
  }
  return NULL;
}

void inl(char *s, char *end);
int write_embedded(char *alt, char *alt_end, char *url, char *url_end,
                   char *title, char *title_end);

/* [text](url "title") and ![alt](src); p points at '[' or '!'.
   returns the position after the link, or NULL if it isn't one */
char *write_link(char *p, char *end) {
  int img = *p == '!';
  char *text = p + 1 + img;
  char *q = match(text - 1, end, '[', ']');
  if (!q || q + 1 >= end || q[1] != '(') return NULL;
  char *r = match(q + 1, end, '(', ')');
  if (!r) return NULL;

  char *url = q + 2, *url_end = url, *title = NULL, *title_end = NULL;
  while (url < r && isspace((unsigned char)*url)) url++;
  url_end = url;
  while (url_end < r && !isspace((unsigned char)*url_end)) url_end++;
  title = url_end;
  while (title < r && isspace((unsigned char)*title)) title++;
  if (title < r && (*title == '"' || *title == '\'')) {
    title_end = r - 1;
    while (title_end > title && *title_end != *title) title_end--;
    title++;
  }

  if (img) {
    /* images link to their url, unless they're already inside a link */
    if (links_only || !write_embedded(text, q, url, url_end, title, title_end)) {
      if (!in_link) { out_s("<a href=\""); write_attr(url, url_end); out_s("\">"); }
      out_s("<img alt=\""); write_attr(text, q);
      out_s("\" src=\"");   write_attr(url, url_end);
      if (title_end > title) { out_s("\" title=\""); write_attr(title, title_end); }
      out_s("\">");
      if (!in_link) out_s("</a>");
    }
  } else {
    out_s("<a href=\""); write_attr(url, url_end);
    if (title_end > title) { out_s("\" title=\""); write_attr(title, title_end); }
    out_s("\">");
    int saved_base = ibase;
    ibase = idepth;
    in_link++;
    inl(text, q);
    in_link--;
    if (code_ticks) { out_s("</code>"); code_ticks = 0; }
    while (idepth > ibase) out_f("</%s>", tag_of(istack[--idepth]));
    ibase = saved_base;
    out_s("</a>");
  }
  return r + 1;
}

/* bare http(s):// link; returns the position after it */
char *write_auto_link(char *p, char *end) {
  char *e = p;
  while (e < end && !isspace((unsigned char)*e) && *e != '<') e++;
  /* don't swallow trailing punctuation, or an unbalanced ')' */
  while (e > p && strchr(".,;:!?'\"*_", e[-1])) e--;
  if (e[-1] == ')' && !memchr(p, '(', e - p)) e--;
  if (in_link) {
    for (char *c = p; c < e; c++) esc(*c);
    return e;
  }
  out_s("<a href=\""); write_attr(p, e); out_s("\">");
  for (char *c = p; c < e; c++) esc(*c);
  out_s("</a>");
  return e;
}

char *mime_of(char *name) {
  if (strend(name, ".png"))  return "image/png";
  if (strend(name, ".jpg") || strend(name, ".jpeg")) return "image/jpeg";
  if (strend(name, ".gif"))  return "image/gif";
  if (strend(name, ".webp")) return "image/webp";
  if (strend(name, ".svg"))  return "image/svg+xml";
  return NULL;
}

/* ![alt](path): embeds a local image as base64, or inserts the contents of
   any other local file as-is. returns 0 (and writes nothing) if path is a url
   or can't be opened */
int write_embedded(char *alt, char *alt_end, char *url, char *url_end,
                   char *title, char *title_end) {
  char name[NAMEBUF_SIZE];
  size_t n = url_end - url, dn = strlen(base_dir);
  if (!n || n + dn >= NAMEBUF_SIZE) return 0;
  if (*url == '#' || !strncmp(url, "//", 2) || !strncmp(url, "data:", 5)) return 0;
  for (char *c = url; c < url_end && *c != '/'; c++)
    if (*c == ':' && c - url > 1) return 0; /* scheme://, mailto: (not C:\) */

  int absolute = *url == '/' || *url == '\\' || (n > 1 && url[1] == ':');
  name[0] = '\0';
  if (!absolute) strcpy(name, base_dir);
  strncat(name, url, n);

  FILE *in = fopen(name, "rb");
  if (!in) return 0;
  char *mime = mime_of(name);
  if (mime) {
    if (!in_link) {
      out_s("<a class=\"embedded\" href=\"");
      write_attr(url, url_end);
      out_s("\">");
      embedded_images = 1;
    }
    out_s("<img alt=\"");
    write_attr(alt, alt_end);
    out_f("\" src=\"data:%s;base64,", mime);
    write_b64_fp(in);
    if (title_end > title) { out_s("\" title=\""); write_attr(title, title_end); }
    out_s("\">");
    if (!in_link) out_s("</a>");
  } else {
    write_fp(in);
  }
  fclose(in);
  return 1;
}

int is_tag_start(char *p, char *end) {
  return p + 1 < end &&
    (isalpha((unsigned char)p[1]) || p[1] == '/' || p[1] == '!' || p[1] == '?');
}

/* writes inline markdown in [s, end) */
void inl(char *s, char *end) {
  static char *delims[] = { "**", "__", "~~", "*", "_" };
  char *p = s;

next:
  while (p < end) {
    char prev = p > s ? p[-1] : ' ';

    /* code spans: `code`, ``code with ` inside`` */
    if (*p == '`') {
      int n = 0;
      char *q = p;
      while (q < end && *q == '`') { q++; n++; }
      if (code_ticks == n) {
        out_s("</code>");
        code_ticks = 0;
      } else if (!code_ticks && has_ticks(n, q, end)) {
        out_s("<code>");
        code_ticks = n;
      } else {
        out_n(p, n);
      }
      p = q;
      continue;
    }
    if (code_ticks) {
      if (in_cell && *p == '\\' && p + 1 < end && p[1] == '|') p++;
      esc(*p++);
      continue;
    }

    /* backslash escapes; a backslash at the end of a line is a line break */
    if (*p == '\\') {
      if (p + 1 == end) { out_s("<br>"); return; }
      if (ispunct((unsigned char)p[1])) { esc(p[1]); p += 2; continue; }
    }

    /* emphasis: *italic*, _italic_, **bold**, __bold__, ~~strike~~.
       the innermost open delimiter closes first, so ***both*** nests */
    if (idepth > ibase) {
      char *d = istack[idepth - 1];
      size_t n = strlen(d);
      if (!strncmp(p, d, n) && p + n <= end &&
          can_close(d, prev, p + n < end ? p[n] : '\0')) {
        toggle(d);
        p += n;
        continue;
      }
    }
    for (size_t i = 0; i < sizeof(delims) / sizeof(*delims); i++) {
      char *d = delims[i];
      size_t n = strlen(d);
      if (strncmp(p, d, n) || p + n > end) continue;
      char after = p + n < end ? p[n] : '\0';
      if (find_inline(d) >= 0) {
        if (can_close(d, prev, after)) toggle(d);
        else out_s(d);
      } else if (!is_space(after) && (d[0] != '_' || !is_alnum(prev)) &&
                 has_closer(d, p + n, end)) {
        toggle(d);
      } else {
        out_s(d);
      }
      p += n;
      goto next;
    }

    /* links and images */
    if (*p == '[' || (*p == '!' && p + 1 < end && p[1] == '[')) {
      char *q = write_link(p, end);
      if (q) { p = q; continue; }
    }

    /* <http://autolinks> and raw html tags */
    if (*p == '<') {
      char *gt = memchr(p, '>', end - p);
      if (gt && (!strncmp(p + 1, "http://", 7) || !strncmp(p + 1, "https://", 8))) {
        out_s("<a href=\""); write_attr(p + 1, gt); out_s("\">");
        for (char *c = p + 1; c < gt; c++) esc(*c);
        out_s("</a>");
        p = gt + 1;
        continue;
      }
      if (gt && is_tag_start(p, end)) {
        out_n(p, gt + 1 - p);
        p = gt + 1;
        continue;
      }
      esc(*p++);
      continue;
    }

    /* bare links */
    if (*p == 'h' && !is_alnum(prev) &&
        (!strncmp(p, "http://", 7) || !strncmp(p, "https://", 8))) {
      p = write_auto_link(p, end);
      continue;
    }


    if (*p == '>') esc(*p);
    else out_c(*p);
    p++;
  }
}

/* writes a line of paragraph text */
void write_text_line(char *s) {
  char *end = s + strlen(s);
  int trailing = 0;
  while (end > s && (end[-1] == ' ' || end[-1] == '\t')) { end--; trailing++; }
  inl(s, end);
  if (trailing >= 2 && !code_ticks) out_s("<br>");
  out_c('\n');
}

/*** block state ***/

enum { C_UL, C_OL, C_QUOTE };
struct { int type, ind; } stack[MAX_DEPTH]; /* open containers, innermost last */
int depth = 0;

int para = 0;       /* 0: no text open, 1: text directly in <li>, 2: inside <p> */
int prev_blank = 1;
int skip_next = 0;  /* next line is a setext underline */
char fence = 0;     /* '`' or '~' when inside a fenced code block */
int fence_len = 0, fence_ind = 0;
int icode = 0, icode_ind = 0; /* inside an indented code block */

#define MAX_COLS 64
int in_table = 0;
int table_open = 0;           /* <table> written; later rows are body rows */
int table_cols = 0;           /* number of columns */
char table_align[MAX_COLS];   /* 'l', 'c', 'r' or 0 for each column */
char **pending = NULL;        /* rows before the first rule, which may be */
int npending = 0, pending_cap = 0; /* header rows (org allows several) */

/* headings: ids already used, and the text of the top heading for <title> */
char **ids = NULL;
int nids = 0, ids_cap = 0;
char *title = NULL;
int title_level = 7;

void end_para(void) {
  close_inlines();
  if (para == 2) out_s("</p>\n");
  para = 0;
}

void end_table(void);

void push(int type, int ind) {
  end_table();
  end_para();
  stack[depth].type = type;
  stack[depth].ind = ind;
  depth++;
  out_s(type == C_UL ? "<ul>\n" : type == C_OL ? "<ol>\n" : "<blockquote>\n");
}

void pop(void) {
  end_table();
  end_para();
  depth--;
  int t = stack[depth].type;
  out_s(t == C_UL ? "</li>\n</ul>\n" : t == C_OL ? "</li>\n</ol>\n" : "</blockquote>\n");
}

int top_is_list(void) { return depth > 0 && stack[depth - 1].type != C_QUOTE; }

int quote_open(void) {
  for (int i = 0; i < depth; i++)
    if (stack[i].type == C_QUOTE) return 1;
  return 0;
}

/* counts leading whitespace (tabs go to the next multiple of 4) */
int indent_of(char *line, char **rest) {
  int col = 0;
  for (; *line == ' ' || *line == '\t'; line++)
    col = *line == '\t' ? (col / 4 + 1) * 4 : col + 1;
  if (rest) *rest = line;
  return col;
}

/* skips at most cols columns of indentation */
char *strip_cols(char *line, int cols) {
  int col = 0;
  while ((*line == ' ' || *line == '\t') && col < cols) {
    col = *line == '\t' ? (col / 4 + 1) * 4 : col + 1;
    line++;
  }
  return line;
}

int is_blank(char *s) {
  while (*s == ' ' || *s == '\t') s++;
  return !*s;
}

/* is s only c's (at least min of them), optionally separated by spaces? */
int is_rule(char *s, char c, int min, int spaces_ok) {
  int n = 0;
  for (; *s; s++) {
    if (*s == c) n++;
    else if (!((*s == ' ' || *s == '\t') && (spaces_ok || !s[strspn(s, " \t")]))) return 0;
  }
  return n >= min;
}

int is_hr(char *s) {
  return is_rule(s, '-', 3, 1) || is_rule(s, '_', 3, 1) || is_rule(s, '*', 3, 1);
}

/* list marker: "- ", "* ", "+ ", "1. " or "1) ". returns the list type, or -1 */
int list_marker(char *s, char **after, char *num) {
  if ((*s == '-' || *s == '*' || *s == '+') && (s[1] == ' ' || s[1] == '\t' || !s[1])) {
    if (after) *after = s[1] ? s + 2 : s + 1;
    return C_UL;
  }
  int n = 0;
  while (isdigit((unsigned char)s[n]) && n < 9) n++;
  if (n && (s[n] == '.' || s[n] == ')') && (s[n + 1] == ' ' || s[n + 1] == '\t' || !s[n + 1])) {
    if (num) { memcpy(num, s, n); num[n] = '\0'; }
    if (after) *after = s[n + 1] ? s + n + 2 : s + n + 1;
    return C_OL;
  }
  return -1;
}

int fence_marker(char *s) {
  int n = 0;
  if (*s != '`' && *s != '~') return 0;
  while (s[n] == *s) n++;
  return n >= 3 ? n : 0;
}

int atx_level(char *s) {
  int n = 0;
  while (s[n] == '#') n++;
  return n >= 1 && n <= 6 && (s[n] == ' ' || s[n] == '\t' || !s[n]) ? n : 0;
}

int is_block_html(char *s) {
  static char *tags[] = {
    "div", "table", "thead", "tbody", "tfoot", "tr", "td", "th", "pre", "ul",
    "ol", "li", "p", "h1", "h2", "h3", "h4", "h5", "h6", "hr", "dl", "dt", "dd",
    "details", "summary", "center", "blockquote", "section", "figure",
    "figcaption", "iframe", "video", "audio", "nav", "header", "footer",
    "article", "aside", "main", "form", "style", "script", "!--", NULL
  };
  if (*s++ != '<') return 0;
  if (*s == '/') s++;
  for (char **t = tags; *t; t++) {
    size_t n = strlen(*t);
    if (!strncmp(s, *t, n) && (!isalnum((unsigned char)s[n])))
      return 1;
  }
  return 0;
}

/* does line start with '>'? if so, strip it (and one space) */
int strip_quote(char **s) {
  if (**s != '>') return 0;
  (*s)++;
  if (**s == ' ') (*s)++;
  return 1;
}

/* appends the plain text of html to b: tags dropped, basic entities decoded */
void html_text(char *html, struct buf *b) {
  static char *ents[][2] = {
    { "&lt;", "<" }, { "&gt;", ">" }, { "&amp;", "&" }, { "&quot;", "\"" },
    { "&nbsp;", " " }, { NULL, NULL }
  };
  buf_add(b, "", 0);
  for (char *p = html; *p; p++) {
    if (*p == '<') {
      char *gt = strchr(p, '>');
      if (gt) { p = gt; continue; }
    }
    if (*p == '&') {
      int i;
      for (i = 0; ents[i][0]; i++)
        if (!strncmp(p, ents[i][0], strlen(ents[i][0]))) break;
      if (ents[i][0]) {
        buf_add(b, ents[i][1], 1);
        p += strlen(ents[i][0]) - 1;
        continue;
      }
    }
    buf_add(b, p, 1);
  }
}

/* makes a unique, github-style id out of heading text: lowercase, spaces
   become '-', punctuation other than '-' and '_' is dropped */
char *make_id(char *text) {
  struct buf id = { 0 };
  buf_add(&id, "", 0);
  for (unsigned char *p = (unsigned char *)text; *p; p++) {
    /* drop unicode punctuation: U+00A0-U+00BF (C2 A0-BF) and the general
       punctuation block U+2000-U+206F (E2 80 xx, E2 81 xx) */
    if ((p[0] == 0xC2 && p[1] >= 0xA0 && p[1] <= 0xBF) ||
        (p[0] == 0xE2 && (p[1] == 0x80 || p[1] == 0x81) && p[2] >= 0x80)) {
      p += p[0] == 0xC2 ? 1 : 2;
      continue;
    }
    if (isalnum(*p) || *p == '-' || *p == '_' || *p >= 0x80) {
      char c = (char)tolower(*p);
      buf_add(&id, &c, 1);
    } else if (*p == ' ' || *p == '\t') {
      buf_add(&id, "-", 1);
    }
  }
  if (!id.n) buf_add(&id, "section", 7);

  size_t base = id.n;
  for (int k = 1;; k++) {
    int taken = 0;
    for (int i = 0; i < nids && !taken; i++) taken = !strcmp(ids[i], id.s);
    if (!taken) break;
    char suffix[16];
    sprintf(suffix, "-%d", k);
    id.n = base;
    buf_add(&id, suffix, strlen(suffix));
  }

  if (nids == ids_cap) {
    ids_cap = ids_cap ? ids_cap * 2 : 32;
    ids = realloc(ids, ids_cap * sizeof(*ids));
    if (!ids) { fputs("error: out of memory\n", stderr); exit(1); }
  }
  return ids[nids++] = id.s;
}

/* writes <hN id="..."> with a '#' link to itself, for the inline text [t, e) */
void write_heading(int level, char *t, char *e) {
  struct buf html = { 0 }, text = { 0 };
  struct buf *saved = sink;
  buf_add(&html, "", 0);
  sink = &html;
  inl(t, e);
  close_inlines();
  sink = saved;

  html_text(html.s, &text);
  char *s = text.s, *end = text.s + text.n;
  while (*s == ' ' || *s == '\t') s++;
  while (end > s && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';

  char *id = make_id(s);
  out_f("<h%d id=\"", level);
  write_attr(id, id + strlen(id));
  out_s("\"><a class=\"anchor\" href=\"#");
  write_attr(id, id + strlen(id));
  out_s("\" aria-hidden=\"true\">#</a>");
  out_n(html.s, html.n);
  out_f("</h%d>\n", level);

  if (level < title_level && *s) {
    free(title);
    title_level = level;
    title = malloc(strlen(s) + 1);
    if (title) strcpy(title, s);
  }
  free(html.s);
  free(text.s);
}

/*** tables ***/

int has_pipe(char *s) {
  for (; *s; s++) {
    if (*s == '\\' && s[1]) s++;
    else if (*s == '|') return 1;
  }
  return 0;
}

/* splits a table row on unescaped pipes into trimmed cells [starts, ends).
   returns the number of cells */
int split_row(char *s, char **starts, char **ends) {
  char *e = s + strlen(s);
  while (*s == ' ' || *s == '\t') s++;
  while (e > s && (e[-1] == ' ' || e[-1] == '\t')) e--;
  if (*s == '|') s++;
  if (e > s && e[-1] == '|' && !(e - 1 > s && e[-2] == '\\')) e--;

  int n = 0;
  char *c = s;
  for (char *q = s;; q++) {
    if (q < e && *q == '\\' && q + 1 < e) { q++; continue; }
    if (q == e || *q == '|') {
      char *a = c, *b = q;
      while (a < b && (*a == ' ' || *a == '\t')) a++;
      while (b > a && (b[-1] == ' ' || b[-1] == '\t')) b--;
      if (n < MAX_COLS) { starts[n] = a; ends[n] = b; n++; }
      if (q == e) break;
      c = q + 1;
    }
  }
  return n;
}

/* is s a rule line? markdown: |---|:--:| or ---|---, org: |---+---|,
   and +---+---+. if align is given, colons set the column alignment */
int is_table_rule(char *s, char *align) {
  int dash = 0, sep = 0;
  for (char *p = s; *p; p++) {
    if (*p == '-') dash = 1;
    else if (*p == '|' || *p == '+') sep = 1;
    else if (*p != ':' && *p != ' ' && *p != '\t') return 0;
  }
  if (!dash || !sep) return 0;
  if (align) {
    char *tmp = malloc(strlen(s) + 1), *starts[MAX_COLS], *ends[MAX_COLS];
    if (!tmp) return 1;
    strcpy(tmp, s);
    for (char *p = tmp; *p; p++) if (*p == '+') *p = '|';
    int n = split_row(tmp, starts, ends);
    for (int i = 0; i < n; i++) {
      int left = starts[i] < ends[i] && *starts[i] == ':';
      int right = ends[i] > starts[i] && ends[i][-1] == ':';
      align[i] = left && right ? 'c' : right ? 'r' : left ? 'l' : 0;
    }
    free(tmp);
  }
  return 1;
}

/* does a table start at s? a row followed by a rule (markdown, or org with
   a header), an org row (starts and ends with '|'), or an org top border */
int table_start(char *s, char *next) {
  char *e = s + strlen(s);
  while (e > s && (e[-1] == ' ' || e[-1] == '\t')) e--;
  if (is_table_rule(s, NULL))
    return (*s == '|' || *s == '+') && (*next == '|' || *next == '+');
  if (!has_pipe(s)) return 0;
  if (is_table_rule(next, NULL)) return 1;
  return *s == '|' && e - s >= 2 && e[-1] == '|';
}

void write_cells(char *s, char *tag) {
  char *starts[MAX_COLS], *ends[MAX_COLS];
  int n = split_row(s, starts, ends);
  char *saved = next_line;
  next_line = ""; /* emphasis can't span cells */
  in_cell = 1;
  out_s("<tr>\n");
  for (int i = 0; i < table_cols; i++) {
    char a = table_align[i];
    if (a) out_f("<%s style=\"text-align:%s\">", tag,
                 a == 'l' ? "left" : a == 'c' ? "center" : "right");
    else out_f("<%s>", tag);
    if (i < n) inl(starts[i], ends[i]);
    close_inlines();
    out_f("</%s>\n", tag);
  }
  out_s("</tr>\n");
  in_cell = 0;
  next_line = saved;
}

/* writes the held back rows, as the header or as the first body rows */
void flush_pending(int header) {
  char *starts[MAX_COLS], *ends[MAX_COLS];
  table_cols = 1;
  for (int i = 0; i < npending; i++) {
    int n = split_row(pending[i], starts, ends);
    if (n > table_cols) table_cols = n;
  }
  out_s(header ? "<table>\n<thead>\n" : "<table>\n<tbody>\n");
  for (int i = 0; i < npending; i++) {
    write_cells(pending[i], header ? "th" : "td");
    free(pending[i]);
  }
  if (header) out_s("</thead>\n<tbody>\n");
  npending = 0;
  table_open = 1;
}

void table_line(char *s) {
  if (is_table_rule(s, NULL)) {
    /* the first rule after some rows ends the header; a rule before any
       rows is an org top border; rules in the body only separate groups */
    if (!table_open && npending) {
      is_table_rule(s, table_align);
      flush_pending(1);
    }
    return;
  }
  if (table_open) {
    write_cells(s, "td");
    return;
  }
  if (npending == pending_cap) {
    pending_cap = pending_cap ? pending_cap * 2 : 8;
    pending = realloc(pending, pending_cap * sizeof(*pending));
    if (!pending) { fputs("error: out of memory\n", stderr); exit(1); }
  }
  pending[npending] = malloc(strlen(s) + 1);
  if (!pending[npending]) { fputs("error: out of memory\n", stderr); exit(1); }
  strcpy(pending[npending++], s);
}

void end_table(void) {
  if (!in_table) return;
  if (!table_open && npending) flush_pending(0); /* no rule: no header */
  if (table_open) out_s("</tbody>\n</table>\n");
  in_table = table_open = 0;
}

void process_line(char *line, char *next) {
  next_line = next;
  if (skip_next) { skip_next = 0; prev_blank = 0; return; }

  char *s;
  int ind = indent_of(line, &s);

  /* fenced code block */
  if (fence) {
    int n = fence_marker(s);
    if (n >= fence_len && *s == fence && is_blank(s + n)) {
      out_s("</code></pre>\n");
      fence = 0;
    } else {
      for (char *c = strip_cols(line, fence_ind); *c; c++) esc(*c);
      out_c('\n');
    }
    return;
  }

  /* indented code block */
  if (icode) {
    char *ns;
    int nind = indent_of(next, &ns);
    if (ind >= icode_ind + 4 && *s) {
      for (char *c = strip_cols(line, icode_ind + 4); *c; c++) esc(*c);
      out_c('\n');
      return;
    }
    if (!*s && *ns && nind >= icode_ind + 4) { out_c('\n'); return; }
    out_s("</code></pre>\n");
    icode = 0;
  }

  /* blockquote */
  int quoted = 0;
  if (ind < 4 && strip_quote(&s)) {
    quoted = 1;
    if (!quote_open()) {
      while (top_is_list() && ind < stack[depth - 1].ind + 2) pop();
      push(C_QUOTE, ind);
    }
    ind = indent_of(s, &s);
  }

  /* lookahead, with any quote marker stripped */
  char *ns;
  int nind = indent_of(next, &ns);
  if (nind < 4 && strip_quote(&ns)) nind = indent_of(ns, &ns);

  /* tables continue until a line without a pipe */
  if (in_table) {
    if (*s && (has_pipe(s) || is_table_rule(s, NULL))) {
      table_line(s);
      return;
    }
    end_table();
  }

  /* blank line: close the paragraph, and decide which containers the
     next line continues */
  if (!*s) {
    end_para();
    prev_blank = 1;
    if (!*next) return; /* decide at the next non-blank line */
    while (depth > 0) {
      if (stack[depth - 1].type == C_QUOTE) {
        if (*next == '>' || next[strspn(next, " \t")] == '>') break;
      } else if (list_marker(ns, NULL, NULL) >= 0 || nind >= stack[0].ind + 2) {
        break;
      }
      pop();
    }
    return;
  }

  int was_blank = prev_blank;
  prev_blank = 0;

  /* a line without '>' after a blank line ends the quote */
  if (!quoted && quote_open() && was_blank)
    while (quote_open()) pop();

  int hr = is_hr(s);
  int item = !hr && list_marker(s, NULL, NULL) >= 0;
  int table = !hr && !item && nind < 4 && table_start(s, ns);
  int block_start = hr || item || table || fence_marker(s) || atx_level(s) ||
                    is_block_html(s);

  /* leave lists this line doesn't belong to */
  if (top_is_list() && !item && (was_blank || block_start))
    while (top_is_list() && ind < stack[depth - 1].ind + 2) pop();

  /* a lazy line after a quote ends it if it starts a new block */
  if (!quoted && quote_open() && block_start && !top_is_list())
    while (quote_open()) pop();

  int base = top_is_list() ? stack[depth - 1].ind + 2 : 0; /* content column */

  /* indented code block */
  if (!para && ind >= base + 4) {
    end_para();
    out_s("<pre><code>");
    icode = 1;
    icode_ind = base;
    for (int k = ind - base - 4; k > 0; k--) out_c(' ');
    for (char *c = s; *c; c++) esc(*c);
    out_c('\n');
    return;
  }

  /* horizontal rules: ---, ***, ___ and === (thick) */
  if (hr) {
    end_para();
    out_s("<hr>\n");
    return;
  }
  if (is_rule(s, '=', 3, 0) && !para) {
    out_s("<hr class=\"thick\">\n");
    return;
  }

  /* fenced code block */
  int n = fence_marker(s);
  if (n) {
    end_para();
    fence = *s;
    fence_len = n;
    fence_ind = ind;
    char *info = s + n;
    while (*info == ' ' || *info == '\t') info++;
    char *info_end = info;
    while (*info_end && !isspace((unsigned char)*info_end) && *info_end != '`') info_end++;
    if (info_end > info) {
      out_s("<pre><code class=\"language-");
      write_attr(info, info_end);
      out_s("\">");
    } else {
      out_s("<pre><code>");
    }
    return;
  }

  /* atx header */
  int level = atx_level(s);
  if (level) {
    end_para();
    char *t = s + level, *e = t + strlen(t);
    while (*t == ' ' || *t == '\t') t++;
    while (e > t && (e[-1] == ' ' || e[-1] == '\t')) e--;
    char *h = e; /* closing #'s */
    while (h > t && h[-1] == '#') h--;
    if (h == t || h[-1] == ' ' || h[-1] == '\t') {
      e = h;
      while (e > t && (e[-1] == ' ' || e[-1] == '\t')) e--;
    }
    write_heading(level, t, e);
    return;
  }

  /* list item */
  char num[16], *after;
  int type = list_marker(s, &after, num);
  if (type >= 0) {
    end_para();
    while (top_is_list() && stack[depth - 1].ind > ind) pop();
    if (top_is_list() && ind < stack[depth - 1].ind + 2 && stack[depth - 1].type != type)
      pop();
    if (top_is_list() && (ind < stack[depth - 1].ind + 2 || depth == MAX_DEPTH)) {
      out_s("</li>\n");
    } else if (depth < MAX_DEPTH) {
      push(type, ind);
    }
    while (*after == ' ' || *after == '\t') after++;

    /* task list item: [ ] or [x] */
    int task = after[0] == '[' && strchr(" xX", after[1]) && after[2] == ']' &&
               (after[3] == ' ' || after[3] == '\t' || !after[3]);
    out_s(task ? "<li class=\"task-list-item\"" : "<li");
    if (type == C_OL) out_f(" value=\"%s\"", num);
    out_s(">");
    if (task) {
      out_s(after[1] == ' ' ? "<input type=\"checkbox\" disabled> "
                            : "<input type=\"checkbox\" disabled checked> ");
      after += 3;
      while (*after == ' ' || *after == '\t') after++;
    }
    para = 1;
    write_text_line(after);
    return;
  }

  /* table */
  if (table) {
    end_para();
    in_table = 1;
    memset(table_align, 0, sizeof(table_align));
    table_line(s);
    return;
  }

  /* html block */
  if (is_block_html(s)) {
    end_para();
    inl(s, s + strlen(s));
    out_c('\n');
    return;
  }

  /* setext header: a line followed by ==== or ---- */
  if (para != 1 && *ns && nind < 4 && (is_rule(ns, '=', 4, 0) || is_rule(ns, '-', 4, 0))) {
    end_para();
    level = *ns == '=' ? 1 : 2;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t')) e--;
    write_heading(level, s, e);
    skip_next = 1;
    return;
  }

  /* paragraph text */
  if (!para) {
    out_s("<p>");
    para = 2;
  }
  write_text_line(s);
}

/* reads a line of any length, without the line ending. NULL on EOF */
char *read_line(FILE *f, char **buf, size_t *cap) {
  size_t n = 0;
  int c;
  while ((c = fgetc(f)) != EOF && c != '\n') {
    if (n + 2 > *cap) {
      *cap = *cap ? *cap * 2 : 256;
      *buf = realloc(*buf, *cap);
      if (!*buf) { fputs("error: out of memory\n", stderr); exit(1); }
    }
    (*buf)[n++] = (char)c;
  }
  if (c == EOF && n == 0) return NULL;
  if (!*buf) { *cap = 256; *buf = malloc(*cap); if (!*buf) exit(1); }
  if (n && (*buf)[n - 1] == '\r') n--;
  (*buf)[n] = '\0';
  return *buf;
}

void write_style(FILE *css, int no_style) {
  if (no_style) return;
  out_s("<style>\n");
  if (css) write_fp(css);
  else out_s(default_css);
  out_s("</style>\n");
}

int main(int argc, char **argv) {
  FILE *css = NULL, *in = stdin;
  char *in_name = NULL;
  int bare = 0, no_style = 0;

  for (int i = 1; i < argc; i++) {
    char *a = argv[i];
    if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
      fputs(help_string, stdout);
      return 0;
    } else if (!strcmp(a, "-c") || !strcmp(a, "--css")) {
      fputs(default_css, stdout);
      return 0;
    } else if (!strcmp(a, "-b") || !strcmp(a, "--bare")) {
      bare = 1;
    } else if (!strcmp(a, "-s") || !strcmp(a, "--single-file")) {
      bare = 0; /* the default; kept for compatibility */
    } else if (!strcmp(a, "-l") || !strcmp(a, "--links")) {
      links_only = 1;
    } else if (!strcmp(a, "-n") || !strcmp(a, "--no-style")) {
      no_style = 1;
    } else if (!strcmp(a, "-")) {
      if (in != stdin) fclose(in);
      in = stdin;
      in_name = NULL;
    } else if (a[0] == '-' && a[1]) {
      fprintf(stderr, "error: unknown option '%s'\n%s", a, help_string);
      return 1;
    } else if (strend(a, ".css")) {
      if (css) fclose(css);
      css = fopen(a, "rb");
      if (!css) { fprintf(stderr, "error: failed to open '%s'\n", a); return 1; }
    } else {
      if (in != stdin) fclose(in);
      in = fopen(a, "rb");
      in_name = a;
      if (!in) { fprintf(stderr, "error: failed to open '%s'\n", a); return 1; }
    }
  }

  /* relative paths in ![](path) are relative to the input file */
  char dir[NAMEBUF_SIZE];
  if (in_name && strlen(in_name) < NAMEBUF_SIZE) {
    strcpy(dir, in_name);
    char *slash = strrchr(dir, '/'), *bslash = strrchr(dir, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
    if (slash) { slash[1] = '\0'; base_dir = dir; }
  }

  /* a full document needs the <title> from the first heading, so the body
     is collected first and written after the <head> */
  struct buf body = { 0 };
  if (bare) {
    write_style(css, no_style);
    out_s("<div class=\"markdown-body\">\n");
  } else {
    buf_add(&body, "", 0);
    sink = &body;
  }

  char *bufs[2] = { NULL, NULL };
  size_t caps[2] = { 0, 0 };
  char *cur = read_line(in, &bufs[0], &caps[0]);
  int c = 0;
  while (cur) {
    char *next = read_line(in, &bufs[!c], &caps[!c]);
    process_line(cur, next ? next : "");
    cur = next;
    c = !c;
  }

  /* close everything still open */
  if (fence || icode) out_s("</code></pre>\n");
  end_table();
  end_para();
  while (depth > 0) pop();
  if (embedded_images) out_s(embed_script);

  if (bare) {
    out_s("</div>\n");
  } else {
    sink = NULL;
    out_s("<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n"
          "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n");
    char *name = title ? title : in_name;
    if (name) {
      out_s("<title>");
      for (; *name; name++) esc(*name);
      out_s("</title>\n");
    }
    write_style(css, no_style);
    out_s("</head>\n<body class=\"markdown-body\">\n");
    out_n(body.s, body.n);
    out_s("</body>\n</html>\n");
  }

  if (css) fclose(css);
  if (in != stdin) fclose(in);
  free(body.s);
  free(bufs[0]);
  free(bufs[1]);
  free(title);
  for (int i = 0; i < nids; i++) free(ids[i]);
  free(ids);
  free(pending);
  return 0;
}
