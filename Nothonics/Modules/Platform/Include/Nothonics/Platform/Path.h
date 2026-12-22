#pragma once

#include <Nothonics/Core/String.h>
#include <Nothonics/Core/StringView.h>

// Path utilities. Engine paths are UTF-8 with '/' separators; '\' is accepted as input on every
// platform and converted. Absolute paths: "/x" (the Web), "C:/x" and "//server/share/x" (Windows).
// Pure string operations: none of these touch the file system.
namespace nt::platform {

// "dir/file.txt" -> "file.txt"; "dir/" -> "".
StringView pathFileName(StringView path);
// "dir/archive.tar.gz" -> "archive.tar"; "dir/.hidden" -> ".hidden".
StringView pathStem(StringView path);
// "dir/archive.tar.gz" -> ".gz"; no extension -> ""; "dir/.hidden" -> "".
StringView pathExtension(StringView path);
// "a/b/c" -> "a/b"; "a" -> ""; "/a" -> "/"; "C:/a" -> "C:/".
StringView pathParent(StringView path);
// Length of the root ("/", "C:/", "C:", "//server/share/"), or 0 for a relative path.
usize pathRootLength(StringView path);
bool pathIsAbsolute(StringView path);

// Lexical normalization: separators become '/', repeated separators and "." are removed, "x/.."
// pairs cancel ("../" beyond the root of an absolute path is dropped; leading ones of a relative
// path are kept), and a trailing separator is removed (except on a root). "" stays "".
String pathNormalize(StringView path);
// Joins with one separator; `b` replaces `a` if it is absolute. The result is normalized.
String pathJoin(StringView a, StringView b);
// "dir/file.txt", ".png" -> "dir/file.png"; an empty extension removes it.
String pathReplaceExtension(StringView path, StringView extension);
// `path` relative to directory `base` (both normalized first), using ".." where needed; returns
// `path` normalized if they have different roots.
String pathRelative(StringView path, StringView base);

// Case-sensitive comparison after normalization.
bool pathEqual(StringView a, StringView b);

} // namespace nt::platform
