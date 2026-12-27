#include "stdafx.h"
#include "ImageFile.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

BOOL LoadMarkImage565(const char* fileName, int width, int height, char* out)
{
	int fileWidth = 0;
	int fileHeight = 0;
	int channels = 0;
	stbi_uc* const pixels = stbi_load(fileName, &fileWidth, &fileHeight, &channels, 3);

	if(0 == pixels)
	{
		return FALSE;
	}
	else if(fileWidth != width || fileHeight != height)
	{
		stbi_image_free(pixels);
		return FALSE;
	}

	// stb_image gives the rows top first, as the marks are sent. FreeImage gave them bottom
	// first, and the old code turned them over.
	for(int i = 0; i < width * height; ++i)
	{
		const stbi_uc* const rgb = pixels + i * 3;
		const WORD pixel = WORD(((rgb[0] >> 3) << 11) | ((rgb[1] >> 2) << 5) | (rgb[2] >> 3));
		memcpy(out + i * sizeof(pixel), &pixel, sizeof(pixel));
	}

	stbi_image_free(pixels);
	return TRUE;
}

BOOL ConvertScreenshotToJpeg(const char* tgaFileName, const char* jpgFileName)
{
	int width = 0;
	int height = 0;
	int channels = 0;
	stbi_uc* const pixels = stbi_load(tgaFileName, &width, &height, &channels, 3);

	if(0 == pixels)
	{
		return FALSE;
	}

	// 100, as FreeImage's JPEG_QUALITYSUPERB was.
	const int written = stbi_write_jpg(jpgFileName, width, height, 3, pixels, 100);
	stbi_image_free(pixels);
	return 0 != written;
}

BOOL ConvertScreenshotToPng(const char* tgaFileName, const char* pngFileName)
{
	int width = 0;
	int height = 0;
	int channels = 0;
	// Three channels: the frame's fourth byte (X8R8G8B8) isn't alpha.
	stbi_uc* const pixels = stbi_load(tgaFileName, &width, &height, &channels, 3);

	if(0 == pixels)
	{
		return FALSE;
	}

	const int written = stbi_write_png(pngFileName, width, height, 3, pixels, width * 3);
	stbi_image_free(pixels);
	return 0 != written;
}
