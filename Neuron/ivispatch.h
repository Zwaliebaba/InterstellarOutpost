#pragma once

#include "pieTypes.h"
#include "Color.h"

#define iV_POLY_MAX_POINTS pie_MAX_POLY_SIZE

// Pack an explicit RGB triple into an opaque ARGB colour.
#define iV_PaletteNearestColour(r, g, b) Color::FROM_RGBA((r), (g), (b), 255)

// Matrix function aliases
#define iV_setGeometricOffset		pie_setGeometricOffset
#define iV_MatrixBegin				pie_MatBegin
#define iV_MatrixEnd				pie_MatEnd
#define iV_MatrixRotateX			pie_MatRotX
#define iV_MatrixRotateY			pie_MatRotY
#define iV_MatrixRotateZ			pie_MatRotZ
#define iV_TRANSLATE				pie_TRANSLATE
