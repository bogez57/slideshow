#pragma once

////////////////////////////////
//~ bgz: images
//
// An image file, decoded and handed to the renderer as a texture. Decoding is
// stb_image's (src\third_party\stb), compiled into this layer: bgz.dll has no
// image decoder, and the app is where one belongs.
//
// Formats are stb_image's: png, jpg, bmp, gif (first frame), tga, psd, hdr,
// pic, pnm. A jpg's EXIF rotation is not read - a photo taken sideways shows
// sideways.

// The longest side a texture can have (Direct3D 11's limit).
#define IMG_MAX_DIM 16384

typedef struct Image_Image Image_Image;
struct Image_Image {
   R_Handle texture; // zero when there is no image
   Vec2S32  size;    // in pixels, as turned
   U32      turns;   // quarter turns clockwise its pixels were turned by, 0 to 3
};

// Whether a file name ends in an extension Image_LoadFromPath can decode.
B32 Image_NameIsImage(String8 name);

// Reads and decodes the file and makes a texture of it, its pixels turned
// clockwise by turns quarter turns first: the renderer draws a texture only
// as it is. On failure the image is zero, and why is printed.
Image_Image Image_LoadFromPath(String8 path, U32 turns);

B32  Image_IsLoaded(Image_Image* image);
void Image_Release(Image_Image* image);
