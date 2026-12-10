# orguli
orguli is a small tool that takes a markdown file and outputs a complete html
page, styled with a built-in stylesheet (or your own). It does half of what
fully-fledged markdown parsers do with a tenth of the size (single ~1250loc C
file).

## Usage
```bash
$ orguli README.md > README.html
```
This outputs a full document with `<head>`, the stylesheet, and a `<title>`
taken from the top-level heading.

The built-in stylesheet is included by default. To use your own, pass a `.css`
file; to start from the built-in one, dump it with `-c`:
```bash
$ orguli -c > style.css
$ vim style.css
$ orguli README.md style.css > README.html
```
Use `-n` to output no `<style>` at all (e.g. when the surrounding page already
has one).

To embed the output in another page, use `-b` (`--bare`). It outputs only the
`<style>` and a `<div class="markdown-body">`, which is handy for
concatenating/processing/piping content:
```bash
#! /bin/bash
# Processes and converts all md files to html
for file in *.md
do
    htmlfile=${file%.md}.html
    cat header.html >> $htmlfile
    process-file $file | orguli -b >> $htmlfile
    cat footer.html >> $htmlfile
done
```

To pipe content to orguli and specify a stylesheet at the same time, use `-` as
the input file:
```
$ cat README.md | orguli -b - style.css | sed 's/http:/https:/g' > out.html
```

Options:
```
-b, --bare         output only a <style> and a <div>, to embed in another page
-l, --links        don't embed ![images](path) and files, link to them
-n, --no-style     do not output any <style>
-c, --css          print the built-in stylesheet and exit
-h, --help         display help and exit
```
`-s` (`--single-file`) is still accepted for old scripts, but does nothing now
that a full document is the default.

I used to render README files in my private git repositories by passing
`orguli -b` to cgit.

## Emphasis
Emphasis works like in standard markdown:

- `*italic*` and `_italic_` give <em>italic</em>
- `**bold**` and `__bold__` give <strong>bold</strong>
- `***both***` and `___both___` give <strong><em>both</em></strong>
- `~~strike~~` gives <del>strike</del>

They can be nested (`**bold *and italic* text**`). `_` inside words
(`snake_case_names`) is left alone, while `*` works inside words too
(`un*freaking*believable`). A delimiter surrounded by spaces (`2 * 10`) or one
that's never closed is output as-is.

## Headings
Every heading gets an id made from its text, the same way GitHub makes them
(lowercase, spaces turned into `-`, punctuation dropped), so you can link to
it with `[see install](#install)`. Duplicate headings get `-1`, `-2`, ... added
to their ids. Hovering over a heading shows a `#` to its left, which links to
the heading itself: click it to jump there and get the link in the address bar.
The `#` stays clickable while you move the mouse over to it, and lingers for a
moment after the mouse leaves.

## Task lists
```
- [ ] not done
- [x] done
```
List items starting with `[ ]` or `[x]` get a (read-only) checkbox. This works
in numbered and nested lists too.

- [ ] not done
- [x] done

## Tables
Both markdown and org-mode tables work:
```
| Name | Size |      | Name | Size |      +------+------+
|------|------|      |------+------|      | Name | Size |
| a    | 1    |      | a    | 1    |      +------+------+
| b    | 2    |      | b    | 2    |      | a    | 1    |
                                          +------+------+
```

| Name | Size |
|------|------|
| a    | 1    |
| b    | 2    |


| Name | Size |
|------+------|
| a    | 1    |
| b    | 2    |

+------+------+
| Name | Size |
+------+------+
| a    | 1    |
| b    | 2    |
+------+------+

- Rows above the first rule (`|---|`, `|---+---|` or `+---+`) are the header.
  Org tables can have several header rows, and a table without any rule has no
  header at all.
- A rule before the first row (an org top border) and rules between body rows
  are skipped.
- Colons in the first rule are optional and set the alignment of the column:
  `|:---|` left, `|:--:|` center, `|---:|` right.
- The pipes on the edges are optional when the second line is a rule
  (`a | b` followed by `--|--`).
- The table ends at the first line without a `|`. Use `\|` for a pipe inside a
  cell, even in `` `code` ``. Rows with fewer cells are padded.

## Install
Run `./build.sh` and then `sudo install -m755 orguli /usr/local/bin/.`

On Windows, run `build.bat` (needs `gcc`, e.g. from MinGW).

## Why?
- No parser does what I want. Most of them have weird ways of behaving, which
  are not documented and only defined in code.
- Rules too complicated. Parsing malformed Markdown is
  [surprisingly complicated](https://spec.commonmark.org/current/)
  and most people don't write complicated things with it, especially when it
  comes to README.md files.
- Extending the other tools is hard compared to a single C99 file. I've found
  that it's faster to just extend orguli than learn the quirks of some large
  parser through trial and error. orguli has its quirks as well, but they're
  easier to learn and avoid.
- Other parsers are meant for untrusted use, thus adding even more code and
  complications to parsing. orguli has no security at all and is only to be used
  by trusted users. When I just want a simple `md2html` binary for my website, I
  don't care about XSS attacks. I can probably trust myself not to pwn me.

## Features
orguli supports most features defined in
[CommonMark](https://spec.commonmark.org/current/) and
[the extended syntax](https://www.markdownguide.org/extended-syntax).
I chose the parts which most people know and use, mostly in their READMEs.

### Missing features
orguli reads one line at a time with a single line of lookahead, and only holds
output back where it must: the rows of a table until its header rule, and the
body until the `<title>` is known. Lists can nest up to 16 levels deep (mixing
`-` and `1.` freely), since nesting is decided by indentation alone. Lists can
go inside quotes and quotes inside lists, but quotes can't be nested in each
other (`>>`).

#### Missing features I plan to support:
1. emoji
2. reflinks (`[text][ref]` with `[ref]: url` anywhere in the file)

#### Missing features which can be added with the help of preprocessors:
1. definition lists
2. footnotes

These features can be implemented with the help of simple preprocessors that
convert unsupported markup into markup that orguli understands or just html
which orguli will skip over.

For example (until orguli supports them itself), reflinks: given the input
file `input.md`:

```
This is [my reflink][my-reflink].

[my-reflink]: https://example.com
```
we can build a pipeline
```bash
$ process-reflinks input.md | orguli > output.html
```
where `process-reflinks` reads `input.md` completely and outputs
```
This is [my reflink](https://example.com)
```
or
```
This is <a href="https://example.com">my reflink</a>
```
orguli would handle both variants easily, converting the first one and skipping
the html in the second.

Writing and maintaining small preprocessors like these for whichever feature one
wants is easier than modifying programs even as small as orguli.

### Extra features
The only extra feature not present in markdown is embedding: by default, an
image pointing to a local file is put directly into the html, which is
extremely useful for single-file documents.

- `![diagram](diagram.png)` embeds the image as base64 (`.png`, `.jpg`,
  `.jpeg`, `.gif`, `.webp` and `.svg`)
- `![](snippet.html)` (or any other file that isn't an image) inserts the
  file's contents as-is
- paths are relative to the markdown file (or to the current directory when
  reading from stdin)
- urls (`![logo](https://...)`) and files that don't exist are left as normal
  `<img>` tags
- `[diagram](diagram.png)`, without the `!`, is always just a link
- every image is clickable and opens its url, unless it's already inside a
  link like `[![img](i.png)](https://...)`. Clicking an embedded image opens
  the embedded copy in a new tab, so it works even when the html file is sent
  on its own. For this, orguli adds a small `<script>` to pages that have
  embedded images. Ctrl- or middle-clicking follows the link to the original
  file instead.

With `-l` (`--links`), nothing is embedded and `![alt](path)` is a plain
`<img>`, like in other markdown converters. Use it when the html will be served
next to the files it refers to.

## Changes
orguli is based on rxi's [doq](https://github.com/rxi/doq), which now seems to
be abandoned. Here is a list of the changes I introduced.

### Added
- support for nested lists (up to 16 levels) and loose lists with
  continuation paragraphs
- support for numbered lists and mixed nesting
- built-in default stylesheet (`-c` to print it, `-n` to omit it)
- `*italic*`, `_italic_`, `**bold**` and `__bold__` (see [Emphasis](#emphasis))
- support for list items starting with `-` and `+`
- support for auto-detecting and linking `http(s)://`
- support for `<inline links like this>`
- support for `![inline images](image_link)`, embedded into the html when the
  image is a local file (`-l` to turn that off), and linked to their url
- support for `[![images nested in links](img_src)](link_href)`
- support for link titles: `[text](url "title")`
- support for fenced code blocks nested in lists, with ```` ``` ```` or `~~~`
- support for ``` ``code spans with ` inside`` ```
- single line lookahead, used for h1 and h2 with `====` and `----` underlines
  (4 or more characters long), table header rules, deciding whether lists and
  quotes continue past blank lines, and checking that emphasis gets closed
- full html documents by default, with a `<title>` from the top heading;
  `-b|--bare` outputs only the `<style>` and `<div>` for embedding
- heading ids, with a `#` link shown on hover
- task lists (`- [ ]` and `- [x]`)
- markdown and org-mode tables, with column alignment
- `-h|--help` option
- `-` as the input file to read from stdin
- autoclosing of everything left open: emphasis at the end of headers, list
  items and paragraphs; lists, quotes and code blocks at the end of the file
- more efficient string functions in place of strstr()
- fix for false emphasis detection on separate chars:<br>
  `2 * 10` will no longer turn into `2 <em> 10`, and an opening delimiter
  is only used when a closing one follows on the same or the next line
- support for `<hr>` (`---`, `***` and `___` for `<hr>`, `===` for
  `<hr class="thick">`)
- support for inline html, including `<br>` tags
- comments where necessary
- `.markdown-body` class to main `<div>` or `<body>`
- support for h4, h5 and h6, and closing `#`s
- support for indented code blocks
- support for lines of any length, and CRLF line endings
- language classes on fenced code blocks (` ```c ` gives
  `<code class="language-c">`)
- two trailing spaces or a trailing `\` for a line break

### Removed
- dependency on `stdbool.h`
- static scope specifiers from all functions
- automatic escape on all text. Anything that looks like an html tag (`<`
  followed by a letter, `/`, `!` or `?`) is output as-is; a lone `<` is
  escaped. If you want something escaped, use backslashes.<br>
  For example, `\<` turns into `&lt;`

## License
This library is free software; you can redistribute it and/or modify it under
the terms of the MIT license. See [LICENSE](./LICENSE) for details.
