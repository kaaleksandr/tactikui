/** @file @brief Numbers of resources with prepared sample images. */
#ifndef TKUI_PICTURE_RESOURCES_H
#define TKUI_PICTURE_RESOURCES_H

/* The same drawing in different formats allows to compare the result of their reading. */
#define TEST_PICTURE_PNG 301
#define TEST_PICTURE_BMP 302
#define TEST_PICTURE_ICO 303
#define TEST_PICTURE_JPG 304
#define TEST_PICTURE_JPEG 305
#define TEST_PICTURE_GIF 306
/* Transparency and multiple frames require separate samples. */
#define TEST_PICTURE_ALPHA 307
#define TEST_PICTURE_ANIMATED 308
/* Additional formats check the reading of headings and the selection of the first page. */
#define TEST_PICTURE_TIFF 309
#define TEST_PICTURE_WDP 310
#define TEST_PICTURE_MULTIPAGE 311
/* These numbers refer to the system resources of the image and icon. */
#define TEST_PICTURE_BITMAP 401
#define TEST_PICTURE_ICON 402

#endif
