#include "TextureManager.h"

TextureManager::TextureManager(AAssetManager* assetManager) : assetManager_(assetManager) {}

std::shared_ptr<TextureAsset> TextureManager::getTexture(const std::string& path) {
    auto it = cache_.find(path);
    if (it != cache_.end()) {
        return it->second;
    }

    auto texture = TextureAsset::loadAsset(assetManager_, path);
    cache_[path] = texture;
    return texture;
}
