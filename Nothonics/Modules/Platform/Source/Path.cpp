#include <Nothonics/Core/Array.h>
#include <Nothonics/Platform/Path.h>

namespace nt::platform {
namespace {

constexpr bool isSeparator(char c) { return c == '/' || c == '\\'; }

usize lastSeparator(StringView path) {
    for (usize i = path.size(); i > 0; --i) {
        if (isSeparator(path[i - 1])) {
            return i - 1;
        }
    }
    return StringView::kNotFound;
}

// Splits the part after the root into components, dropping empty ones and ".".
void splitComponents(StringView rest, Array<StringView>& out) {
    usize start = 0;
    for (usize i = 0; i <= rest.size(); ++i) {
        if (i == rest.size() || isSeparator(rest[i])) {
            const StringView part = rest.substr(start, i - start);
            if (!part.empty() && part != ".") {
                out.push(part);
            }
            start = i + 1;
        }
    }
}

// The root with '/' separators ("C:/", "//server/share/", "/").
void appendRoot(String& out, StringView root) {
    for (char c : root) {
        out.append(isSeparator(c) ? '/' : c);
    }
}

// Normalized components (".." resolved) of `path`; returns the root length.
usize resolve(StringView path, Array<StringView>& components) {
    const usize rootLength = pathRootLength(path);
    Array<StringView> raw;
    splitComponents(path.substr(rootLength), raw);
    for (const StringView& part : raw) {
        if (part == "..") {
            if (!components.empty() && components.back() != "..") {
                components.pop();
            } else if (rootLength == 0) {
                components.push(part); // a relative path may start with ".."
            } // beyond the root of an absolute path: dropped
        } else {
            components.push(part);
        }
    }
    return rootLength;
}

} // namespace

usize pathRootLength(StringView path) {
    if (path.size() >= 2 && isSeparator(path[0]) && isSeparator(path[1])) {
        // UNC: //server/share/
        usize i = 2;
        u32 parts = 0;
        while (i < path.size() && parts < 2) {
            while (i < path.size() && !isSeparator(path[i])) ++i;
            ++parts;
            if (i < path.size()) ++i; // the separator after server or share
        }
        return i;
    }
    if (path.size() >= 2 && path[1] == ':' &&
        ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z'))) {
        return path.size() >= 3 && isSeparator(path[2]) ? 3 : 2;
    }
    return !path.empty() && isSeparator(path[0]) ? 1 : 0;
}

bool pathIsAbsolute(StringView path) {
    const usize root = pathRootLength(path);
    return root > 0 && !(root == 2 && path[1] == ':'); // "C:" alone is drive-relative
}

StringView pathFileName(StringView path) {
    const usize root = pathRootLength(path);
    const usize separator = lastSeparator(path);
    if (separator == StringView::kNotFound) {
        return path.substr(root);
    }
    return separator + 1 < root ? StringView() : path.substr(separator + 1);
}

StringView pathExtension(StringView path) {
    const StringView name = pathFileName(path);
    for (usize i = name.size(); i > 1; --i) {
        if (name[i - 1] == '.') {
            return name.substr(i - 1);
        }
    }
    return {};
}

StringView pathStem(StringView path) {
    const StringView name = pathFileName(path);
    return name.substr(0, name.size() - pathExtension(path).size());
}

StringView pathParent(StringView path) {
    const usize root = pathRootLength(path);
    usize end = path.size();
    while (end > root && isSeparator(path[end - 1])) {
        --end; // ignore trailing separators
    }
    usize i = end;
    while (i > root && !isSeparator(path[i - 1])) {
        --i;
    }
    if (i <= root) {
        return path.substr(0, root);
    }
    usize parentEnd = i - 1;
    while (parentEnd > root && isSeparator(path[parentEnd - 1])) {
        --parentEnd;
    }
    return path.substr(0, parentEnd > root ? parentEnd : root);
}

String pathNormalize(StringView path) {
    String result;
    if (path.empty()) {
        return result;
    }
    Array<StringView> components;
    const usize rootLength = resolve(path, components);
    appendRoot(result, path.substr(0, rootLength));
    for (u32 i = 0; i < components.size(); ++i) {
        if (i > 0) {
            result.append('/');
        }
        result.append(components[i]);
    }
    if (result.size() == 0) {
        result.append('.'); // a relative path that cancelled out, such as "a/.."
    }
    return result;
}

String pathJoin(StringView a, StringView b) {
    if (a.empty() || pathIsAbsolute(b)) {
        return pathNormalize(b);
    }
    if (b.empty()) {
        return pathNormalize(a);
    }
    String joined(a);
    joined.append('/');
    joined.append(b);
    return pathNormalize(joined);
}

String pathReplaceExtension(StringView path, StringView extension) {
    const StringView current = pathExtension(path);
    String result(path.substr(0, path.size() - current.size()));
    if (!extension.empty()) {
        if (extension[0] != '.') {
            result.append('.');
        }
        result.append(extension);
    }
    return result;
}

String pathRelative(StringView path, StringView base) {
    String normalizedPath = pathNormalize(path);
    const String normalizedBase = pathNormalize(base);
    const usize pathRoot = pathRootLength(normalizedPath);
    const usize baseRoot = pathRootLength(normalizedBase);
    if (normalizedPath.view().substr(0, pathRoot) != normalizedBase.view().substr(0, baseRoot)) {
        return normalizedPath;
    }
    Array<StringView> pathParts;
    Array<StringView> baseParts;
    resolve(normalizedPath.view(), pathParts);
    resolve(normalizedBase.view(), baseParts);
    if (baseParts.size() == 1 && baseParts[0] == ".") {
        baseParts.clear();
    }
    u32 common = 0;
    while (common < pathParts.size() && common < baseParts.size() && pathParts[common] == baseParts[common]) {
        ++common;
    }
    String result;
    for (u32 i = common; i < baseParts.size(); ++i) {
        if (result.size() > 0) result.append('/');
        result.append("..");
    }
    for (u32 i = common; i < pathParts.size(); ++i) {
        if (result.size() > 0) result.append('/');
        result.append(pathParts[i]);
    }
    if (result.size() == 0) {
        result.append('.');
    }
    return result;
}

bool pathEqual(StringView a, StringView b) { return pathNormalize(a) == pathNormalize(b).view(); }

} // namespace nt::platform
