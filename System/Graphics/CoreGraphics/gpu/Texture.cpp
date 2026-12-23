// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "gpu/Texture.h"

#include <GLES3/gl3.h>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/gl/GrGLTypes.h"

namespace tilanux::ui::gpu {
namespace {

using Textures = std::vector<std::shared_ptr<Texture>>;
std::mutex lock;
std::unordered_map<GrRecordingContext*, Textures> textures;

void discard(GrDirectContext* context, bool all)
{
    Textures retired;
    {
        std::lock_guard guard(lock);
        auto it = textures.find(context);
        if (it == textures.end())
            return;
        auto& pool = it->second;
        if (all) {
            retired.swap(pool);
        } else {
            std::erase_if(pool, [&](const auto& texture) {
                if (texture.use_count() != 1)
                    return false;
                retired.push_back(texture);
                return true;
            });
        }
        if (pool.empty())
            textures.erase(it);
    }
    bool deleted = false;
    for (auto& texture : retired) {
        texture->owner = nullptr;
        texture->image.reset();
        texture->surface.reset();
        if (texture->name && !context->abandoned()) {
            glDeleteTextures(1, &texture->name);
            deleted = true;
        }
    }
    if (deleted)
        context->resetContext(kTextureBinding_GrGLBackendState);
}

} // namespace

std::shared_ptr<Texture> makeTexture(GrRecordingContext* context)
{
    auto result = std::make_shared<Texture>();
    result->owner = context;
    std::lock_guard guard(lock);
    textures[context].push_back(result);
    return result;
}

void collectTextures(GrDirectContext* context)
{
    discard(context, false);
}

void releaseTextures(GrDirectContext* context)
{
    discard(context, true);
}

} // namespace tilanux::ui::gpu
