#include "block_renderer.h"
#include "vm_stream_reader.h"
#include "../../shared_include/opcode.h"
#include <sstream>

std::string BlockRenderer::render_aligned_line(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const char* align,
    const NodeRenderer& render_node
) {
    std::ostringstream innerHtml;
    while (offset < size) {
        OpCode peek_op = static_cast<OpCode>(data[offset]);
        if (peek_op == OpCode::TextEnd) {
            offset++;
            break;
        }
        if (peek_op == OpCode::Heading1 || peek_op == OpCode::Heading2 || peek_op == OpCode::Heading3 ||
            peek_op == OpCode::Accordion || peek_op == OpCode::ConstDecl ||
            peek_op == OpCode::LetDecl || peek_op == OpCode::Reassign ||
            peek_op == OpCode::CenterAlign || peek_op == OpCode::RightAlign || peek_op == OpCode::LeftAlign) {
            break;
        }

        size_t before = offset;
        innerHtml << render_node(design_color, data, size, offset, constants);
        if (offset <= before) break;
    }

    std::ostringstream ss;
    ss << "<div style=\"text-align: " << align << ";\">" << innerHtml.str() << "</div>\n";
    return ss.str();
}

std::string BlockRenderer::render_heading(
    int level,
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    std::string anchor = VmStreamReader::read_string(data, size, offset);
    std::ostringstream innerHtml;

    while (offset < size) {
        OpCode peek_op = static_cast<OpCode>(data[offset]);
        if (peek_op == OpCode::TextEnd) {
            offset++;
            break;
        }
        if (peek_op == OpCode::Heading1 || peek_op == OpCode::Heading2 || peek_op == OpCode::Heading3 ||
            peek_op == OpCode::Accordion || peek_op == OpCode::ConstDecl ||
            peek_op == OpCode::CenterAlign || peek_op == OpCode::RightAlign || peek_op == OpCode::LeftAlign) {
            break;
        }

        size_t before = offset;
        innerHtml << render_node(design_color, data, size, offset, constants);
        if (offset <= before) break;
    }

    int hTag = (level == 1) ? 2 : (level == 2) ? 3 : 4;
    std::ostringstream ss;
    if (!anchor.empty()) {
        ss << "<a href=\"#" << anchor << "\"><h" << hTag << " class=\"header_" << design_color << "\">"
           << innerHtml.str() << "</h" << hTag << "></a>\n";
    } else {
        ss << "<h" << hTag << " class=\"header_" << design_color << "\">"
           << innerHtml.str() << "</h" << hTag << ">\n";
    }
    return ss.str();
}

std::string BlockRenderer::render_accordion(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    uint8_t brace_level = 0;
    uint8_t headingLevel = 0;
    uint8_t is_open_raw = 0;
    if (!VmStreamReader::read_u8(data, size, offset, brace_level)) return "";
    if (!VmStreamReader::read_u8(data, size, offset, headingLevel)) return "";
    if (!VmStreamReader::read_u8(data, size, offset, is_open_raw)) return "";
    bool isOpen = (is_open_raw != 0);

    uint16_t title_size = 0;
    if (!VmStreamReader::read_u16_le(data, size, offset, title_size)) return "";

    size_t title_end = VmStreamReader::can_read(data, size, offset, title_size) ? (offset + title_size) : size;
    std::string titleHtml = "";
    while (offset < title_end && offset < size) {
        titleHtml += render_node(design_color, data, size, offset, constants);
    }
    offset = title_end;

    uint16_t children_size = 0;
    if (!VmStreamReader::read_u16_le(data, size, offset, children_size)) return "";

    size_t children_end = VmStreamReader::can_read(data, size, offset, children_size) ? (offset + children_size) : size;
    std::ostringstream innerHtml;
    while (offset < children_end && offset < size) {
        innerHtml << render_node(design_color, data, size, offset, constants);
    }
    offset = children_end;

    int hNum = 2;
    if (headingLevel >= 1 && headingLevel <= 3) {
        hNum = headingLevel + 1;
    }

    std::string current_icon = isOpen ? open_icon : close_icon;
    std::string stateClass = isOpen ? "accordion-open" : "accordion-close";

    std::ostringstream ss;
    ss << "<div class=\"accordion-container\">\n"
       << "  <h" << hNum << " class=\"accordion-header header_" << design_color << "\">\n"
       << "    <svg aria-hidden=\"true\" focusable=\"false\" role=\"img\" xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 448 512\" style=\"width: 1em; height: 1em;\">" << current_icon << "</svg>\n"
       << "    " << titleHtml << "\n"
       << "  </h" << hNum << ">\n"
       << "  <div class=\"accordion-content " << stateClass << "\">\n"
       << "    <div class=\"accordion-content-inner\">\n"
       << innerHtml.str()
       << "    </div>\n"
       << "  </div>\n"
       << "</div>\n";
    return ss.str();
}