#define COBJMACROS
#include "png.h"

#include <initguid.h>

#include "com.h"

#include <wincodec.h>

static bool write_to(IWICImagingFactory *factory, const wchar_t *path, const uint8_t *pixels,
	int width, int height) {
	IWICStream *stream = NULL;
	IWICBitmapEncoder *encoder = NULL;
	IWICBitmapFrameEncode *frame = NULL;
	WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
	IWICBitmap *bitmap = NULL;
	UINT stride = (UINT)width * 4;
	HRESULT hr = IWICImagingFactory_CreateStream(factory, &stream);
	if (SUCCEEDED(hr)) hr = IWICStream_InitializeFromFilename(stream, path, GENERIC_WRITE);
	if (SUCCEEDED(hr))
		hr = IWICImagingFactory_CreateEncoder(factory, &GUID_ContainerFormatPng, NULL, &encoder);
	if (SUCCEEDED(hr))
		hr = IWICBitmapEncoder_Initialize(encoder, (IStream *)stream, WICBitmapEncoderNoCache);
	if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_CreateNewFrame(encoder, &frame, NULL);
	if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Initialize(frame, NULL);
	if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetSize(frame, (UINT)width, (UINT)height);
	if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetPixelFormat(frame, &format);
	if (SUCCEEDED(hr))
		hr = IWICImagingFactory_CreateBitmapFromMemory(factory, (UINT)width, (UINT)height,
			&GUID_WICPixelFormat32bppBGR, stride, stride * (UINT)height, (BYTE *)pixels, &bitmap);
	/* Drops the unused byte on the way. */
	if (SUCCEEDED(hr))
		hr = IWICBitmapFrameEncode_WriteSource(frame, (IWICBitmapSource *)bitmap, NULL);
	if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Commit(frame);
	if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Commit(encoder);
	if (bitmap) IWICBitmap_Release(bitmap);
	if (frame) IWICBitmapFrameEncode_Release(frame);
	if (encoder) IWICBitmapEncoder_Release(encoder);
	if (stream) IWICStream_Release(stream);
	return SUCCEEDED(hr);
}

bool png_write(const wchar_t *path, const uint8_t *pixels, int width, int height) {
	IWICImagingFactory *factory;
	if (FAILED(com_create(&CLSID_WICImagingFactory, &IID_IWICImagingFactory, (void **)&factory)))
		return false;
	bool written = write_to(factory, path, pixels, width, height);
	IWICImagingFactory_Release(factory);
	if (!written) DeleteFileW(path);
	return written;
}

static bool read_from(IWICImagingFactory *factory, const wchar_t *path, uint8_t *pixels, int w, int h) {
	IWICBitmapDecoder *decoder = NULL;
	IWICBitmapFrameDecode *frame = NULL;
	IWICBitmapScaler *scaler = NULL;
	IWICFormatConverter *converter = NULL;
	HRESULT hr = IWICImagingFactory_CreateDecoderFromFilename(factory, path, NULL, GENERIC_READ,
		WICDecodeMetadataCacheOnDemand, &decoder);
	if (SUCCEEDED(hr)) hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
	if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateBitmapScaler(factory, &scaler);
	if (SUCCEEDED(hr))
		hr = IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource *)frame, (UINT)w, (UINT)h, WICBitmapInterpolationModeFant);
	if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateFormatConverter(factory, &converter);
	if (SUCCEEDED(hr))
		hr = IWICFormatConverter_Initialize(converter, (IWICBitmapSource *)scaler, &GUID_WICPixelFormat32bppBGR,
			WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom);
	if (SUCCEEDED(hr)) hr = IWICFormatConverter_CopyPixels(converter, NULL, (UINT)w * 4, (UINT)(w * h * 4), pixels);
	if (converter) IWICFormatConverter_Release(converter);
	if (scaler) IWICBitmapScaler_Release(scaler);
	if (frame) IWICBitmapFrameDecode_Release(frame);
	if (decoder) IWICBitmapDecoder_Release(decoder);
	return SUCCEEDED(hr);
}

bool picture_read(const wchar_t *path, uint8_t *pixels, int w, int h) {
	IWICImagingFactory *factory;
	if (FAILED(com_create(&CLSID_WICImagingFactory, &IID_IWICImagingFactory, (void **)&factory))) return false;
	bool read = read_from(factory, path, pixels, w, h);
	IWICImagingFactory_Release(factory);
	return read;
}
