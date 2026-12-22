/**
 @file stb.h
 Single umbrella header for the libstb public API. `cmake/DynamicVersion.cmake`
 (and `version.py`, and pyproject's regex) parse the LIBSTB_VERSION_* macros
 below to derive the project version - keep them as plain
 `#define NAME NUMBER` lines.
 */

#ifndef LIBSTB_H
#define LIBSTB_H

#define LIBSTB_VERSION_MAJOR 0
#define LIBSTB_VERSION_MINOR 12
#define LIBSTB_VERSION_PATCH 3

#ifdef __cplusplus
#include "stb/export.hpp"
#include "stb/error.hpp"
#include "stb/path.hpp"
#include "stb/util.hpp"
#include "stb/str_cat.hpp"
#include "stb/logging.hpp"
#include "stb/logging_os.hpp"
#include "stb/threads.hpp"
#include "stb/parallel.hpp"
#include "stb/color.hpp"
#include "stb/mat.hpp"
#include "stb/image.hpp"
#include "stb/filter.hpp"
#include "stb/denoise.hpp"
#include "stb/tone.hpp"
#include "stb/colorspace.hpp"
#include "stb/metrics.hpp"
#include "stb/threshold.hpp"
#include "stb/morphology.hpp"
#include "stb/warp.hpp"
#include "stb/components.hpp"
#include "stb/region_map.hpp"
#include "stb/superpixel.hpp"
#include "stb/outline.hpp"
#include "stb/raster.hpp"
#include "stb/font.hpp"
#include "stb/rtl.hpp"
#include "stb/draw.hpp"
#include "stb/zlib.hpp"
#endif

#endif  // LIBSTB_H
