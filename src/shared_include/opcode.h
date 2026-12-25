#pragma once
#include <cstdint>

enum class OpCode : uint8_t {
    TextBegin     = 0x02,
    TextEnd       = 0x03,
    CenterAlign   = 0x04,
    RightAlign    = 0x05,
    LeftAlign     = 0x06,
    ColorText     = 0x07,
    SizeText      = 0x08,
    Heading1      = 0x09,
    Heading2      = 0x0A,
    Heading3      = 0x0B,
    Accordion     = 0x0C,
    Strikethrough = 0x0D,
    LinkText      = 0x0E,
    BoldText      = 0x0F,
    ItalicText    = 0x10,
    ConstDecl     = 0x11,
    VarUse        = 0x12,
    LetDecl       = 0x13,
    Reassign      = 0x14,
    FunctionDecl  = 0x15,
    ReturnStmt    = 0x16,
    FunctionCall  = 0x17,
};