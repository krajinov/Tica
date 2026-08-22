#include <android/imagedecoder.h>
#include "TextureAsset.h"
#include "AndroidOut.h"
#include "Utility.h"

namespace {
// RAII wrappers so AAsset and AImageDecoder are always released, even on error paths.
struct AAssetDeleter {
    void operator()(AAsset* asset) const { if (asset) AAsset_close(asset); }
};

struct AImageDecoderDeleter {
    void operator()(AImageDecoder* decoder) const { if (decoder) AImageDecoder_delete(decoder); }
};
} // namespace

std::shared_ptr<TextureAsset>
TextureAsset::loadAsset(AAssetManager *assetManager, const std::string &assetPath) {
    // Open the asset; return nullptr if the file doesn't exist.
    std::unique_ptr<AAsset, AAssetDeleter> asset(
        AAssetManager_open(assetManager, assetPath.c_str(), AASSET_MODE_BUFFER));
    if (!asset) {
        aout << "TextureAsset: failed to open '" << assetPath << "'" << std::endl;
        return nullptr;
    }

    // Create an image decoder.
    AImageDecoder *rawDecoder = nullptr;
    auto result = AImageDecoder_createFromAAsset(asset.get(), &rawDecoder);
    if (result != ANDROID_IMAGE_DECODER_SUCCESS) {
        aout << "TextureAsset: failed to decode '" << assetPath << "'" << std::endl;
        return nullptr;
    }
    std::unique_ptr<AImageDecoder, AImageDecoderDeleter> decoder(rawDecoder);

    // Decode as 8-bit RGBA.
    AImageDecoder_setAndroidBitmapFormat(decoder.get(), ANDROID_BITMAP_FORMAT_RGBA_8888);

    const AImageDecoderHeaderInfo *header = AImageDecoder_getHeaderInfo(decoder.get());
    auto width  = AImageDecoderHeaderInfo_getWidth(header);
    auto height = AImageDecoderHeaderInfo_getHeight(header);
    auto stride = AImageDecoder_getMinimumStride(decoder.get());

    auto pixelData = std::make_unique<std::vector<uint8_t>>(height * stride);
    auto decodeResult = AImageDecoder_decodeImage(
            decoder.get(), pixelData->data(), stride, pixelData->size());
    if (decodeResult != ANDROID_IMAGE_DECODER_SUCCESS) {
        aout << "TextureAsset: decode failed for '" << assetPath << "'" << std::endl;
        return nullptr;
    }
    // decoder and asset are released automatically here.

    // Create an OpenGL texture.
    GLuint textureId;
    glGenTextures(1, &textureId);
    glBindTexture(GL_TEXTURE_2D, textureId);

    // Clamp to edge — required for correct alpha blending at sprite borders.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Bilinear filtering only; 2D sprites don't need mipmaps.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Upload pixel data.
    glTexImage2D(
            GL_TEXTURE_2D,    // target
            0,                // mip level
            GL_RGBA,          // internal format
            width,            // width
            height,           // height
            0,                // border (always 0)
            GL_RGBA,          // format
            GL_UNSIGNED_BYTE, // type
            pixelData->data() // data
    );

    return std::shared_ptr<TextureAsset>(new TextureAsset(textureId));
}

TextureAsset::~TextureAsset() {
    // return texture resources
    glDeleteTextures(1, &textureID_);
    textureID_ = 0;
}