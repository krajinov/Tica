#ifndef TICA_TEXTUREMANAGER_H
#define TICA_TEXTUREMANAGER_H

#include <string>
#include <unordered_map>
#include <memory>
#include "TextureAsset.h"

class TextureManager {
public:
    TextureManager(AAssetManager* assetManager);

    std::shared_ptr<TextureAsset> getTexture(const std::string& path);

private:
    AAssetManager* assetManager_;
    std::unordered_map<std::string, std::shared_ptr<TextureAsset>> cache_;
};

#endif // TICA_TEXTUREMANAGER_H
