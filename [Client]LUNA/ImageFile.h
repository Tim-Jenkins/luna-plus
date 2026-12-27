#pragma once

// Image files the client reads and writes itself, with stb_image (#84). They replace FreeImage,
// which was a prebuilt 32-bit DLL.

// Loads a .bmp mark image of exactly width x height pixels into out as 16-bit RGB565 pixels,
// top row first: width * 2 bytes a row, as guild and family marks are sent. FALSE if the file
// can't be read or is another size; out is then unchanged.
BOOL LoadMarkImage565(const char* fileName, int width, int height, char* out);

// Writes the .tga screenshot from the renderer as a .jpg. FALSE if it can't be read or written.
BOOL ConvertScreenshotToJpeg(const char* tgaFileName, const char* jpgFileName);

// Writes the .tga screenshot from the renderer as a lossless .png, for capture mode (#88). FALSE
// if it can't be read or written.
BOOL ConvertScreenshotToPng(const char* tgaFileName, const char* pngFileName);
