#pragma once

#include "pieTypes.h"
#include "Color.h"

#define iV_POLY_MAX_POINTS pie_MAX_POLY_SIZE

// Named UI colours - ARGB values mapped to the nearest Color.h constant.
#define COL_TRANS			Color::TRANSPARENT
#define COL_BLACK			Color::BLACK
#define COL_BLUE			Color::NAVY
#define COL_GREEN			Color::GREEN
#define COL_CYAN			Color::Teal
#define COL_RED				Color::MAROON
#define COL_MAGENTA			Color::Purple
#define COL_BROWN			Color::SaddleBrown
#define COL_GREY			Color::GRAY
#define COL_DARKGREY		Color::BLACK
#define COL_LIGHTBLUE		Color::BLUE
#define COL_LIGHTGREEN		Color::LIME
#define COL_LIGHTCYAN		Color::CYAN
#define COL_LIGHTRED		Color::Red
#define COL_LIGHTMAGENTA	Color::MAGENTA
#define COL_YELLOW			Color::YELLOW
#define COL_WHITE			Color::WHITE

#define iV_COL_TRANS				COL_TRANS
#define iV_COL_BLACK				COL_BLACK
#define iV_COL_BLUE					COL_BLUE
#define iV_COL_GREEN				COL_GREEN
#define iV_COL_CYAN					COL_CYAN
#define iV_COL_RED					COL_RED
#define iV_COL_MAGENTA  			COL_MAGENTA
#define iV_COL_BROWN				COL_BROWN
#define iV_COL_GREY					COL_GREY
#define iV_COL_DARKGREY				COL_DARKGREY
#define iV_COL_LIGHTBLUE			COL_LIGHTBLUE
#define iV_COL_LIGHTGREEN			COL_LIGHTGREEN
#define iV_COL_LIGHTCYAN			COL_LIGHTCYAN
#define iV_COL_LIGHTRED				COL_LIGHTRED
#define iV_COL_LIGHTMAGENTA			COL_LIGHTMAGENTA
#define iV_COL_YELLOW				COL_YELLOW
#define iV_COL_WHITE				COL_WHITE

// Pack an explicit RGB triple into an opaque ARGB colour.
#define iV_PaletteNearestColour(r, g, b)	Color::FromRGBA((r), (g), (b), 255)

// Matrix function aliases
#define iV_setGeometricOffset		pie_setGeometricOffset
#define iV_MatrixBegin				pie_MatBegin
#define iV_MatrixEnd				pie_MatEnd
#define iV_MatrixRotateX			pie_MatRotX
#define iV_MatrixRotateY			pie_MatRotY
#define iV_MatrixRotateZ			pie_MatRotZ
#define iV_TRANSLATE				pie_TRANSLATE

// Memory aliases
#define iV_HeapAlloc(size) MALLOC(size)
#define iV_HeapFree(pointer,size) FREE(pointer)
