// This file is part of WrathClassicAPI.
//
// WrathClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// WrathClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// WrathClassicAPI. If not, see <https://www.gnu.org/licenses/>.

// The file and opening-tag line of each parsed XML element (see NodeLine.h).
//
// The file: FrameXML_ProcessFile loads every file a TOC lists and every
// <Include>, parsing the XML and building its nodes inside the call, so the
// innermost call in progress names the file.
//
// The line: XMLTree_Load parses a whole document in one XML_Parse, and expat
// reports start tags in document order. This client's expat has no line
// getter linked in, so the start handler's hook walks the document itself,
// from the last start tag to the next one, counting lines on the way. In
// well-formed XML a '<' opens a tag, an end tag, a comment, a CDATA section,
// a processing instruction or a declaration; the walk steps over all but the
// first.
//
// Nodes are pooled: XMLNode::Recycle puts a document's nodes on a free list
// that later parses take nodes from, and the destructor frees them. Both drop
// the nodes' entries, so a node only carries a line while it is the element it
// was parsed as. Templates (virtual top-level nodes) are kept, with theirs.

#include "xml/NodeLine.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Xml::NodeLine {

namespace {

std::unordered_map<const void *, Location> g_lines;
// Each path once; set elements keep their address.
std::unordered_set<std::string> g_paths;
std::vector<const char *> g_files;

// The document XMLTree_Load is parsing: no handler of it parses again.
struct Document {
    const char *file = nullptr; // nullptr: not a loaded file, so nothing is recorded
    const char *end = nullptr;
    const char *cursor = nullptr; // just past the last start tag's '<'
    int line = 1;                 // the cursor's line
};
Document g_document;

// Line breaks in [from, to), as expat counts them: LF, CR LF and a lone CR.
int CountLines(const char *from, const char *to, const char *end) {
    int lines = 0;
    for (const char *p = from; p < to; ++p)
        if (*p == '\n' || (*p == '\r' && (p + 1 >= end || p[1] != '\n')))
            ++lines;
    return lines;
}

bool StartsWith(const char *p, const char *end, const char *prefix) {
    const size_t n = std::strlen(prefix);
    return static_cast<size_t>(end - p) >= n && std::memcmp(p, prefix, n) == 0;
}

// The first `close` at or after `p`, or `end`; the position just past it.
const char *PastClose(const char *p, const char *end, const char *close) {
    const size_t n = std::strlen(close);
    for (; static_cast<size_t>(end - p) >= n; ++p)
        if (std::memcmp(p, close, n) == 0)
            return p + n;
    return end;
}

// The line of the next start tag, moving the cursor past its '<'; 0 when the
// document has none left.
int NextStartTag(Document &d) {
    const char *p = d.cursor;
    while (p < d.end) {
        const void *found = std::memchr(p, '<', static_cast<size_t>(d.end - p));
        if (found == nullptr)
            break;
        const char *lt = static_cast<const char *>(found);
        const char *next;
        if (StartsWith(lt, d.end, "<!--"))
            next = PastClose(lt + 4, d.end, "-->");
        else if (StartsWith(lt, d.end, "<![CDATA["))
            next = PastClose(lt + 9, d.end, "]]>");
        else if (StartsWith(lt, d.end, "<?"))
            next = PastClose(lt + 2, d.end, "?>");
        else if (StartsWith(lt, d.end, "<!") || StartsWith(lt, d.end, "</"))
            next = PastClose(lt + 2, d.end, ">");
        else {
            d.line += CountLines(p, lt, d.end);
            d.cursor = lt + 1;
            return d.line;
        }
        d.line += CountLines(p, next, d.end);
        p = next;
    }
    d.line += CountLines(p, d.end, d.end);
    d.cursor = d.end;
    return 0;
}

using ProcessFile_t = int(__cdecl *)(const char *filename, const char *wrapper, void *md5, void *status);
ProcessFile_t g_processFile = nullptr;

int __cdecl ProcessFile_h(const char *filename, const char *wrapper, void *md5, void *status) {
    g_files.push_back(filename != nullptr ? g_paths.emplace(filename).first->c_str() : nullptr);
    const int result = g_processFile(filename, wrapper, md5, status);
    g_files.pop_back();
    return result;
}

using TreeLoad_t = void *(__cdecl *)(const char *data, uint32_t size);
TreeLoad_t g_treeLoad = nullptr;

void *__cdecl TreeLoad_h(const char *data, uint32_t size) {
    g_document = {};
    if (data != nullptr && !g_files.empty()) {
        g_document.file = g_files.back();
        g_document.end = data + size;
        g_document.cursor = data;
    }
    void *tree = g_treeLoad(data, size);
    g_document = {};
    return tree;
}

using BeginElement_t = void(__cdecl *)(void *tree, const char *name, const char **atts);
BeginElement_t g_beginElement = nullptr;

void __cdecl BeginElement_h(void *tree, const char *name, const char **atts) {
    g_beginElement(tree, name, atts);
    const void *node = *reinterpret_cast<const void *const *>(static_cast<const uint8_t *>(tree) +
                                                              Offsets::OFF_XMLTREE_CURRENT);
    if (node == nullptr)
        return;
    const int line = g_document.file != nullptr ? NextStartTag(g_document) : 0;
    if (line > 0)
        g_lines[node] = {g_document.file, line};
    else
        g_lines.erase(node);
}

using NodeRelease_t = void(__fastcall *)(void *node);
NodeRelease_t g_recycle = nullptr;
NodeRelease_t g_destroy = nullptr;

void __fastcall Recycle_h(void *node) {
    g_lines.erase(node);
    g_recycle(node);
}

void __fastcall Destroy_h(void *node) {
    g_lines.erase(node);
    g_destroy(node);
}

const Game::HookAutoRegister _processFile{Offsets::FUN_FRAMEXML_PROCESS_FILE,
                                          reinterpret_cast<void *>(&ProcessFile_h),
                                          reinterpret_cast<void **>(&g_processFile)};
const Game::HookAutoRegister _treeLoad{Offsets::FUN_XMLTREE_LOAD, reinterpret_cast<void *>(&TreeLoad_h),
                                       reinterpret_cast<void **>(&g_treeLoad)};
const Game::HookAutoRegister _beginElement{Offsets::FUN_XMLTREE_BEGIN_ELEMENT,
                                           reinterpret_cast<void *>(&BeginElement_h),
                                           reinterpret_cast<void **>(&g_beginElement)};
const Game::HookAutoRegister _recycle{Offsets::FUN_XMLNODE_RECYCLE, reinterpret_cast<void *>(&Recycle_h),
                                      reinterpret_cast<void **>(&g_recycle)};
const Game::HookAutoRegister _destroy{Offsets::FUN_XMLNODE_DESTRUCTOR, reinterpret_cast<void *>(&Destroy_h),
                                      reinterpret_cast<void **>(&g_destroy)};

} // namespace

const Location *Get(const void *node) {
    const auto it = g_lines.find(node);
    return it != g_lines.end() ? &it->second : nullptr;
}

int FileDepth() { return static_cast<int>(g_files.size()); }

} // namespace Xml::NodeLine
