/** @file demo_assets.h @brief Encoded image samples shared by the galleries and examples. */
#ifndef TACTIK_DEMO_ASSETS_H
#define TACTIK_DEMO_ASSETS_H
#include <stddef.h>

/* Manual build without CMake looks for external samples relative to the working directory. */
#ifndef TACTIK_DEMO_ASSET_DIRECTORY
#define TACTIK_DEMO_ASSET_DIRECTORY "examples/shared"
#endif

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Source picture_sample.bmp; fixed bytes of the program lifetime. */
extern const unsigned char demo_picture_bytes[];
/** @brief The BMP size in bytes; does not include additional closing bytes. */
extern const size_t demo_picture_size;
/** @brief Source orbit.gif; fixed bytes of the program lifetime. */
extern const unsigned char demo_animation_bytes[];
/** @brief The size of the GIF in bytes; does not include additional closing bytes. */
extern const size_t demo_animation_size;
/** @brief Source sprite_theme_atlas.png; fixed bytes of the program lifetime. */
extern const unsigned char demo_sprite_atlas_bytes[];
/** @brief The sprite atlas PNG size in bytes. */
extern const size_t demo_sprite_atlas_size;
/** @brief Encoded PNG bytes of the light Classic sprite atlas for the program lifetime. */
extern const unsigned char demo_classic_sprite_light_bytes[];
/** @brief Size of the light Classic PNG in bytes. */
extern const size_t demo_classic_sprite_light_size;
/** @brief Encoded PNG bytes of the dark Classic sprite atlas for the program lifetime. */
extern const unsigned char demo_classic_sprite_dark_bytes[];
/** @brief Size of the dark Classic PNG in bytes. */
extern const size_t demo_classic_sprite_dark_size;

#ifdef __cplusplus
}
#endif
#endif
