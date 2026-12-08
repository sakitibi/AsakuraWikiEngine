#include "inline_renderer.h"
#include "vm_stream_reader.h"
#include <sstream>

std::string InlineRenderer::escape_attr(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '"':  out += "&quot;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            default:   out += c; break;
        }
    }
    return out;
}

std::string InlineRenderer::render_text(const uint8_t* data, size_t size, size_t& offset) {
    std::string text = VmStreamReader::read_string(data, size, offset);
    VmStreamReader::expect_end(data, size, offset);
    return text;
}

std::string InlineRenderer::render_color(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    std::string color = VmStreamReader::read_string(data, size, offset);
    std::string bgColor = VmStreamReader::read_string(data, size, offset);
    std::string innerHtml = render_node(design_color, data, size, offset, constants);

    std::ostringstream ss;
    ss << "<span style=\"";
    if (!color.empty()) {
        ss << "color: " << escape_attr(color) << ";";
    }
    if (!bgColor.empty()) {
        ss << "background-color: " << escape_attr(bgColor) << ";";
    }
    ss << "\">" << innerHtml << "</span>";
    return ss.str();
}

std::string InlineRenderer::render_size(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    std::string sizeVal = VmStreamReader::read_string(data, size, offset);
    std::string innerHtml = render_node(design_color, data, size, offset, constants);

    std::ostringstream ss;
    ss << "<span style=\"font-size: " << escape_attr(sizeVal) << "px;\">" << innerHtml << "</span>";
    return ss.str();
}

std::string InlineRenderer::render_strikethrough(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    std::string innerHtml = render_node(design_color, data, size, offset, constants);
    return "<span class=\"strike-through\">" + innerHtml + "</span>";
}

std::string InlineRenderer::render_bold(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    std::string innerHtml = render_node(design_color, data, size, offset, constants);
    return "<span class=\"fw-bold\">" + innerHtml + "</span>";
}

std::string InlineRenderer::render_italic(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    std::string innerHtml = render_node(design_color, data, size, offset, constants);
    return "<span class=\"fst-italic\">" + innerHtml + "</span>";
}

std::string InlineRenderer::render_link(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    std::string url = VmStreamReader::read_string(data, size, offset);
    std::string hover = VmStreamReader::read_string(data, size, offset);
    std::string innerHtml = render_node(design_color, data, size, offset, constants);

    std::ostringstream ss;
    ss << "<a href=\"" << escape_attr(url) << "\"";
    if (!hover.empty()) {
        ss << " title=\"" << escape_attr(hover) << "\"";
    }
    ss << ">" << innerHtml << "</a>";
    return ss.str();
}