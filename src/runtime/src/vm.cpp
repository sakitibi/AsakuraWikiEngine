#include "../../shared_include/opcode.h"
#include "vm.h"
#include <vector>
#include <string>
#include <sstream>

std::string WikiVM::render(const std::string design_color, const uint8_t* data, size_t size) {
    std::ostringstream html;
    size_t offset = 0;
    std::map<std::string, ConstValue> constants;

    while (offset < size) {
        html << render_node(design_color, data, size, offset, constants);
    }

    return html.str();
}

ConstValue WikiVM::evaluate_complex_value(const std::string& design_color, const uint8_t* data, size_t size, size_t& offset, size_t end_offset, std::map<std::string, ConstValue>& constants) {
    ConstValue val;
    if (offset >= end_offset || offset >= size) return val;

    uint8_t marker = data[offset++];
    if (marker == 0x51) {
        val.type = ValueType::Array;
        if (offset + 2 > size) return val;
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count; ++i) {
            val.array_elements.push_back(evaluate_complex_value(design_color, data, size, offset, end_offset, constants));
        }
    }
    else if (marker == 0x52) {
        val.type = ValueType::Object;
        if (offset + 2 > size) return val;
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count; ++i) {
            std::string key = read_string(data, offset);
            ConstValue fieldVal = evaluate_complex_value(design_color, data, size, offset, end_offset, constants);
            val.object_fields[key] = fieldVal;
        }
    }
    else if (marker == 0x53) {
        val.type = ValueType::Primitive;
        size_t temp_offset = offset;
        std::ostringstream prim_ss;
        prim_ss << render_node(design_color, data, size, temp_offset, constants);
        val.primitive_value = prim_ss.str();
        offset = temp_offset;
    }
    else {
        offset--;
    }

    return val;
}

ConstValue WikiVM::resolve_path(const ConstValue& root, const std::string& path) {
    ConstValue current = root;
    size_t i = 0;
    while (i < path.size()) {
        while (i < path.size() && (path[i] == ' ' || path[i] == '.')) i++;
        if (i >= path.size()) break;

        if (path[i] == '[') {
            i++;
            size_t close_idx = path.find(']', i);
            if (close_idx == std::string::npos) break;
            std::string idx_str = path.substr(i, close_idx - i);
            int index = std::stoi(idx_str);
            i = close_idx + 1;

            if (current.type == ValueType::Array && index >= 0 && index < current.array_elements.size()) {
                current = current.array_elements[index];
            } else {
                return {ValueType::Primitive, "", {}, {}};
            }
        } else {
            size_t next_dot = path.find('.', i);
            size_t next_bracket = path.find('[', i);
            size_t end = path.size();
            if (next_dot != std::string::npos && next_dot < end) end = next_dot;
            if (next_bracket != std::string::npos && next_bracket < end) end = next_bracket;

            std::string key = path.substr(i, end - i);
            i = end;

            if (current.type == ValueType::Object && current.object_fields.find(key) != current.object_fields.end()) {
                current = current.object_fields[key];
            } else {
                return {ValueType::Primitive, "", {}, {}};
            }
        }
    }
    return current;
}

std::string WikiVM::render_node(const std::string design_color, const uint8_t* data, size_t size, size_t& offset, std::map<std::string, ConstValue>& constants) {
    if (offset >= size) return "";

    OpCode op = static_cast<OpCode>(data[offset++]);
    std::ostringstream ss;

    switch (op) {
        case OpCode::TextBegin: {
            std::string text = read_string(data, offset);
            expect_end(data, size, offset);
            return text;
        }
        case OpCode::CenterAlign: {
            std::ostringstream innerHtml;
            while (offset < size) {
                size_t temp_offset = offset;
                if (temp_offset >= size) break;
                OpCode next_op = static_cast<OpCode>(data[temp_offset]);

                if (next_op == OpCode::Heading1 || next_op == OpCode::Heading2 || next_op == OpCode::Heading3 ||
                    next_op == OpCode::Accordion || next_op == OpCode::ConstDecl ||
                    next_op == OpCode::CenterAlign || next_op == OpCode::RightAlign || next_op == OpCode::LeftAlign) {
                    break;
                }

                innerHtml << render_node(design_color, data, size, offset, constants);

                if (next_op == OpCode::TextEnd) {
                    break;
                }
            }
            ss << "<div style=\"text-align: center;\">" << innerHtml.str() << "</div>\n";
            return ss.str();
        }
        case OpCode::RightAlign: {
            std::ostringstream innerHtml;
            while (offset < size) {
                size_t temp_offset = offset;
                if (temp_offset >= size) break;
                OpCode next_op = static_cast<OpCode>(data[temp_offset]);

                if (next_op == OpCode::Heading1 || next_op == OpCode::Heading2 || next_op == OpCode::Heading3 ||
                    next_op == OpCode::Accordion || next_op == OpCode::ConstDecl ||
                    next_op == OpCode::CenterAlign || next_op == OpCode::RightAlign || next_op == OpCode::LeftAlign) {
                    break;
                }

                innerHtml << render_node(design_color, data, size, offset, constants);

                if (next_op == OpCode::TextEnd) {
                    break;
                }
            }
            ss << "<div style=\"text-align: right;\">" << innerHtml.str() << "</div>\n";
            return ss.str();
        }
        case OpCode::LeftAlign: {
            std::ostringstream innerHtml;
            while (offset < size) {
                size_t temp_offset = offset;
                if (temp_offset >= size) break;
                OpCode next_op = static_cast<OpCode>(data[temp_offset]);

                if (next_op == OpCode::Heading1 || next_op == OpCode::Heading2 || next_op == OpCode::Heading3 ||
                    next_op == OpCode::Accordion || next_op == OpCode::ConstDecl ||
                    next_op == OpCode::CenterAlign || next_op == OpCode::RightAlign || next_op == OpCode::LeftAlign) {
                    break;
                }

                innerHtml << render_node(design_color, data, size, offset, constants);

                if (next_op == OpCode::TextEnd) {
                    break;
                }
            }
            ss << "<div style=\"text-align: left;\">" << innerHtml.str() << "</div>\n";
            return ss.str();
        }
        case OpCode::ColorText: {
            std::string color = read_string(data, offset);
            std::string bgColor = read_string(data, offset);
            
            std::string innerHtml = render_node(design_color, data, size, offset, constants);

            ss << "<span style=\"";
            if (!color.empty()) {
                ss << "color: " << color << "; ";
            }
            if (!bgColor.empty()) {
                ss << "background-color: " << bgColor << "; ";
            }
            ss << "\">" << innerHtml << "</span>";
            return ss.str();
        }
        case OpCode::SizeText: {
            std::string sizeVal = read_string(data, offset);
            
            std::string innerHtml = render_node(design_color, data, size, offset, constants);

            ss << "<span style=\"font-size: " << sizeVal << "px;\">" << innerHtml << "</span>";
            return ss.str();
        }
        case OpCode::Strikethrough: {
            std::string innerHtml = render_node(design_color, data, size, offset, constants);
            ss << "<span class=\"strike-through\">" << innerHtml << "</span>";
            return ss.str();
        }
        case OpCode::BoldText: {
            std::string innerHtml = render_node(design_color, data, size, offset, constants);
            ss << "<span class=\"fw-bold\">" << innerHtml << "</span>";
            return ss.str();
        }
        case OpCode::ItalicText: {
            std::string innerHtml = render_node(design_color, data, size, offset, constants);
            ss << "<span class=\"fst-italic\">" << innerHtml << "</span>";
            return ss.str();
        }
        case OpCode::LinkText: {
            std::string url = read_string(data, offset);
            std::string hover = read_string(data, offset);
            std::string innerHtml = render_node(design_color, data, size, offset, constants);

            ss << "<a href=\"" << url << "\"";
            if (!hover.empty()) {
                ss << " title=\"" << hover << "\"";
            }
            ss << ">" << innerHtml << "</a>";
            return ss.str();
        }
        case OpCode::Heading1: {
            std::string anchor = read_string(data, offset);
            std::string innerHtml = render_node(design_color, data, size, offset, constants);
            expect_end(data, size, offset);
            if (!anchor.empty()) {
                ss << "<a href=\"#" << anchor << "\"><h2 class=\"header_" << design_color << "\">" << innerHtml << "</h2></a>\n";
            } else {
                ss << "<h2 class=\"header_" << design_color << "\">" << innerHtml << "</h2>\n";
            }
            return ss.str();
        }
        case OpCode::Heading2: {
            std::string anchor = read_string(data, offset);
            std::string innerHtml = render_node(design_color, data, size, offset, constants);
            expect_end(data, size, offset);
            if (!anchor.empty()) {
                ss << "<a href=\"#" << anchor << "\"><h3 class=\"header_" << design_color << "\">" << innerHtml << "</h3></a>\n";
            } else {
                ss << "<h3 class=\"header_" << design_color << "\">" << innerHtml << "</h3>\n";
            }
            return ss.str();
        }
        case OpCode::Heading3: {
            std::string anchor = read_string(data, offset);
            std::string innerHtml = render_node(design_color, data, size, offset, constants);
            expect_end(data, size, offset);
            if (!anchor.empty()) {
                ss << "<a href=\"#" << anchor << "\"><h4 class=\"header_" << design_color << "\">" << innerHtml << "</h4></a>\n";
            } else {
                ss << "<h4 class=\"header_" << design_color << "\">" << innerHtml << "</h4>\n";
            }
            return ss.str();
        }
        case OpCode::ConstDecl: {
            std::string varName = read_string(data, offset);
            std::string varType = read_string(data, offset);

            if (offset + 2 > size) break;
            uint16_t val_size = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
            offset += 2;

            size_t val_end = offset + val_size;
            
            ConstValue evaluatedVal = evaluate_complex_value(design_color, data, size, offset, val_end, constants);
            constants[varName] = evaluatedVal;

            offset = val_end;
            return "";
        }
        case OpCode::Accordion: {
            offset++;
            uint8_t headingLevel = data[offset++];
            bool isOpen = (data[offset++] != 0);
            
            if (offset + 2 > size) break;
            uint16_t title_size = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
            offset += 2;

            size_t title_end = offset + title_size;
            std::string titleHtml = "";
            while (offset < title_end && offset < size) {
                titleHtml += render_node(design_color, data, size, offset, constants);
            }
            offset = title_end;

            if (offset + 2 > size) break;
            uint16_t children_size = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
            offset += 2;

            size_t children_end = offset + children_size;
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
        case OpCode::VarUse: {
            std::string varName = read_string(data, offset);
            std::string varPath = read_string(data, offset);

            if (constants.find(varName) != constants.end()) {
                ConstValue resolved = resolve_path(constants[varName], varPath);
                if (resolved.type == ValueType::Primitive) {
                    ss << resolved.primitive_value;
                } else {
                    ss << "[Complex Value]";
                }
            }
            return ss.str();
        }
        default:
            return "";
    }
    return "";
}

std::string WikiVM::read_string(const uint8_t* data, size_t& offset) {
    uint8_t len = data[offset++];
    std::string str(reinterpret_cast<const char*>(&data[offset]), len);
    offset += len;
    return str;
}

void WikiVM::expect_end(const uint8_t* data, size_t size, size_t& offset) {
    if (offset < size && static_cast<OpCode>(data[offset]) == OpCode::TextEnd) {
        offset++;
    }
}