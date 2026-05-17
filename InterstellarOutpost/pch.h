#pragma once

#include "NeuronClient.h"

// Frequently-included game headers for build performance
// These are included in 50+ files each and have significant build time impact
#include "Base.h"              // Included in 67 files, base object definitions
#include "ObjectDef.h"         // Included in 92 files, 1130ms impact
#include "DroidDef.h"          // Included in 94 files, 885ms impact
#include "StatsDef.h"          // Included in 94 files, 429ms impact
#include "StructureDef.h"      // Included in 93 files, 589ms impact
#include "DisplayDef.h"        // Included in 98 files, 879ms impact
#include "Objects.h"           // Included in 83 files, 1371ms impact
#include "Bullet.h"            // Included in 83 files, 524ms impact
#include "Map.h"               // Included in 51 files, 1078ms impact
#include "ivisdef.h"           // Included in 101 files, 561ms impact
#include "pieTypes.h"          // Included in 102 files, 391ms impact
#include "HCI.h"               // Included in 48 files, 383ms impact
#include "Order.h"             // Included in 60 files, 202ms impact
#include "widget.h"            // Included in 47 files, 220ms impact
