// The version number of the whole mod. Only here: both plugins, their Windows details, VISE, the log, the installer, the readme and the zip take it from this file.
// Also read by the resource compiler (src/version.rc) and by package.py, so it holds nothing but these lines.
#define SMOKE_MAJOR 4
#define SMOKE_MINOR 1
#define SMOKE_PATCH 14
#define SMOKE_TEXT_(x) #x
#define SMOKE_TEXT(x) SMOKE_TEXT_(x)
#define SMOKE_VERSION_FULL SMOKE_TEXT(SMOKE_MAJOR) "." SMOKE_TEXT(SMOKE_MINOR) "." SMOKE_TEXT(SMOKE_PATCH)
#if SMOKE_PATCH == 0
#define SMOKE_VERSION SMOKE_TEXT(SMOKE_MAJOR) "." SMOKE_TEXT(SMOKE_MINOR)
#else
#define SMOKE_VERSION SMOKE_VERSION_FULL
#endif
