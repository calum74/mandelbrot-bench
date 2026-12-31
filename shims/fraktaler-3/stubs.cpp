// Functions that are needed to link Fraktaler 3, but are never called. They are
// for reading and writing images.

#include "jpeg.h"
#include "png.h"
#include "source.h"

const char *fraktaler_3_version_string = "";

std::string read_png_comment(const std::string &) { return {}; }
std::string read_jpeg_comment(const std::string &) { return {}; }

// Only used by the user interface
#include "floatexp.h"
extern floatexp<float, int> newton_relative_start;
floatexp<float, int> newton_relative_start = 1;
extern const char *colour_default_glsl;
const char *colour_default_glsl = "";
