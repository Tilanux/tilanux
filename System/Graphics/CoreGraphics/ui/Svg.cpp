// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/Svg.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include <mutex>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <utility>

#include "base/Strings.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/codec/SkPngDecoder.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorFilter.h"
#include "include/core/SkPaint.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/private/SkTArray.h"
#include "modules/skresources/include/SkResources.h"
#include "modules/svg/include/SkSVGSVG.h"

namespace tilanux::ui {

void registerImageCodecs()
{
    static std::once_flag once;
    std::call_once(once, [] {
        SkCodecs::Register(SkPngDecoder::Decoder());
        SkCodecs::Register(SkJpegDecoder::Decoder());
    });
}

// The value of an attribute in a start tag's attribute text, and where it is.
static std::optional<std::pair<size_t, size_t>> attributeValue(const std::string& attributes, std::string_view name)
{
    for (size_t at = attributes.find(name); at != std::string::npos; at = attributes.find(name, at + 1)) {
        if (at > 0 && !std::isspace(static_cast<unsigned char>(attributes[at - 1])))
            continue;
        size_t i = at + name.size();
        while (i < attributes.size() && std::isspace(static_cast<unsigned char>(attributes[i])))
            ++i;
        if (i >= attributes.size() || attributes[i] != '=')
            continue;
        ++i;
        while (i < attributes.size() && std::isspace(static_cast<unsigned char>(attributes[i])))
            ++i;
        if (i >= attributes.size() || (attributes[i] != '"' && attributes[i] != '\''))
            continue;
        const size_t end = attributes.find(attributes[i], i + 1);
        if (end == std::string::npos)
            return std::nullopt;
        return std::pair{i + 1, end};
    }
    return std::nullopt;
}

// The bounds of path data made of straight lines only (M, L, H, V, Z, in
// either case); nothing for curves or arcs.
static std::optional<SkRect> lineBounds(const std::string& data)
{
    std::optional<SkRect> bounds;
    double x = 0;
    double y = 0;
    double startX = 0;
    double startY = 0;
    char command = 0;
    size_t i = 0;
    const auto skip = [&] {
        while (i < data.size() && (std::isspace(static_cast<unsigned char>(data[i])) || data[i] == ','))
            ++i;
    };
    const auto number = [&](double& out) {
        skip();
        const char* begin = data.c_str() + i;
        char* end = nullptr;
        out = std::strtod(begin, &end);
        if (end == begin)
            return false;
        i += size_t(end - begin);
        return true;
    };
    // By hand: SkRect::join skips the empty rect a point is.
    const auto add = [&] {
        const SkScalar px = SkScalar(x);
        const SkScalar py = SkScalar(y);
        if (!bounds)
            bounds = SkRect::MakeLTRB(px, py, px, py);
        else
            bounds->setLTRB(std::min(bounds->left(), px), std::min(bounds->top(), py), std::max(bounds->right(), px),
                            std::max(bounds->bottom(), py));
    };
    while (true) {
        skip();
        if (i >= data.size())
            break;
        if (std::isalpha(static_cast<unsigned char>(data[i])))
            command = data[i++];
        const bool relative = std::islower(static_cast<unsigned char>(command));
        double a = 0;
        double b = 0;
        switch (base::strings::toAsciiLower(command)) {
        case 'm':
        case 'l':
            if (!number(a) || !number(b))
                return std::nullopt;
            x = relative ? x + a : a;
            y = relative ? y + b : b;
            if (base::strings::toAsciiLower(command) == 'm') {
                startX = x;
                startY = y;
                // Further pairs are lines.
                command = relative ? 'l' : 'L';
            }
            break;
        case 'h':
            if (!number(a))
                return std::nullopt;
            x = relative ? x + a : a;
            break;
        case 'v':
            if (!number(a))
                return std::nullopt;
            y = relative ? y + a : a;
            break;
        case 'z':
            x = startX;
            y = startY;
            break;
        default:
            return std::nullopt;
        }
        add();
    }
    return bounds;
}

// Skia's transform parser requires whitespace or commas between numbers, whereas
// SVG also allows a sign alone (e.g. "translate(-384.57-499.8)").
static std::string spacedTransforms(std::string svg)
{
    for (const char* attribute : {"transform=\"", "transform='", "gradientTransform=\"", "gradientTransform='",
                                  "patternTransform=\"", "patternTransform='"}) {
        const size_t length = std::strlen(attribute);
        for (size_t at = svg.find(attribute); at != std::string::npos;) {
            if (at > 0 && !std::isspace(static_cast<unsigned char>(svg[at - 1]))) {
                at = svg.find(attribute, at + length);
                continue;
            }
            const size_t start = at + length;
            const char quote = attribute[length - 1];
            const size_t end = svg.find(quote, start);
            if (end == std::string::npos)
                break;
            const std::string value = svg.substr(start, end - start);
            std::string spaced;
            spaced.reserve(value.size() + 8);
            for (size_t i = 0; i < value.size(); ++i) {
                if ((value[i] == '-' || value[i] == '+') && i > 0
                    && (std::isdigit(static_cast<unsigned char>(value[i - 1])) || value[i - 1] == '.')) {
                    spaced += ' ';
                }
                spaced += value[i];
            }
            if (spaced.size() != value.size())
                svg.replace(start, value.size(), spaced);
            at = svg.find(attribute, start + spaced.size() + 1);
        }
    }
    return svg;
}

// What Skia's SVG renderer leaves out: <style> rules for
// class selectors, put into each element's style attribute ahead of its own
// declarations, base64 data URIs broken over lines, and sign-separated
// transform numbers.
static std::string prepareSvg(std::string svg)
{
    svg = spacedTransforms(std::move(svg));
    for (size_t at = svg.find("data:"); at != std::string::npos; at = svg.find("data:", at + 5)) {
        const size_t end = svg.find_first_of("\"'", at);
        if (end == std::string::npos)
            break;
        std::string value = svg.substr(at, end - at);
        std::erase_if(value, [](char c) { return std::isspace(static_cast<unsigned char>(c)); });
        svg.replace(at, end - at, value);
    }

    // Skia lays a pattern out in user space whatever its units; one in the
    // bounding box units of the rect it fills gets that box as its transform.
    for (size_t at = svg.find("<pattern"); at != std::string::npos; at = svg.find("<pattern", at + 1)) {
        size_t end = svg.find('>', at);
        if (end == std::string::npos)
            break;
        std::string tag = svg.substr(at, end - at);
        const auto value = [&tag](std::string_view name) {
            const auto found = attributeValue(tag, name);
            return found ? tag.substr(found->first, found->second - found->first) : std::string();
        };
        const std::string units = value("patternUnits");
        if (value("patternContentUnits") != "objectBoundingBox" || (!units.empty() && units != "objectBoundingBox")
            || !value("patternTransform").empty() || value("id").empty())
            continue;
        const size_t use = svg.find("url(#" + value("id") + ")");
        const size_t element = use == std::string::npos ? std::string::npos : svg.rfind('<', use);
        if (element == std::string::npos || svg.find('>', element) < use)
            continue;
        const std::string filler = svg.substr(element, svg.find('>', element) - element);
        std::optional<SkRect> box;
        if (filler.starts_with("<rect")) {
            const auto number = [&filler](std::string_view name, double fallback) {
                const auto found = attributeValue(filler, name);
                return found ? std::atof(filler.substr(found->first, found->second - found->first).c_str()) : fallback;
            };
            box = SkRect::MakeXYWH(SkScalar(number("x", 0)), SkScalar(number("y", 0)), SkScalar(number("width", 0)),
                                   SkScalar(number("height", 0)));
        } else if (filler.starts_with("<path")) {
            // Colloid's shadows fill a rectangle drawn as a path; as a rect it
            // takes the transform like one (Skia's own box for a path gives
            // a one-pixel tile, a uniform grey).
            const auto d = attributeValue(filler, "d");
            if (d) {
                box = lineBounds(filler.substr(d->first, d->second - d->first));
                if (box) {
                    char geometry[160];
                    snprintf(geometry, sizeof(geometry), "x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\"",
                             double(box->x()), double(box->y()), double(box->width()), double(box->height()));
                    std::string rect = filler;
                    // From the attribute's name to its closing quote.
                    const size_t name = rect.rfind(" d=", d->first);
                    rect.replace(name + 1, d->second + 1 - (name + 1), geometry);
                    rect.replace(0, 5, "<rect");
                    svg.replace(element, filler.size(), rect);
                    // The pattern may come after the element.
                    if (element < at) {
                        at += rect.size() - filler.size();
                        end += rect.size() - filler.size();
                    }
                }
            }
        }
        if (!box || box->width() <= 0 || box->height() <= 0)
            continue;
        char transform[160];
        snprintf(transform, sizeof(transform), " patternTransform=\"matrix(%g 0 0 %g %g %g)\"", double(box->width()),
                 double(box->height()), double(box->x()), double(box->y()));
        svg.insert(end, transform);
    }

    std::unordered_map<std::string, std::string> rules;
    for (size_t at = svg.find("<style"); at != std::string::npos; at = svg.find("<style", at + 1)) {
        const size_t open = svg.find('>', at);
        const size_t close = svg.find("</style>", at);
        if (open == std::string::npos || close == std::string::npos)
            break;
        std::string css = svg.substr(open + 1, close - open - 1);
        for (const char* marker : {"<![CDATA[", "]]>"}) {
            if (const size_t found = css.find(marker); found != std::string::npos)
                css.erase(found, std::strlen(marker));
        }
        size_t from = 0;
        for (size_t brace = css.find('{'); brace != std::string::npos; brace = css.find('{', from)) {
            const size_t end = css.find('}', brace);
            if (end == std::string::npos)
                break;
            // Skia stops at an empty declaration, so they are joined without any.
            std::string declarations;
            std::stringstream parts(css.substr(brace + 1, end - brace - 1));
            std::string part;
            while (std::getline(parts, part, ';')) {
                part = base::strings::trimmed(part);
                if (!part.empty())
                    declarations += part + ";";
            }
            std::stringstream selectors(css.substr(from, brace - from));
            std::string selector;
            while (std::getline(selectors, selector, ',')) {
                selector = base::strings::trimmed(selector);
                const bool simpleClass = selector.size() > 1 && selector[0] == '.'
                        && selector.find_first_of(" .>+~:[#\t\n", 1) == std::string::npos;
                if (simpleClass)
                    rules[selector.substr(1)] += declarations;
            }
            from = end + 1;
        }
    }
    if (rules.empty())
        return svg;

    std::string out;
    out.reserve(svg.size());
    size_t from = 0;
    for (size_t tag = svg.find('<'); tag != std::string::npos; tag = svg.find('<', from)) {
        const size_t end = svg.find('>', tag);
        if (end == std::string::npos)
            break;
        std::string element = svg.substr(tag, end - tag);
        out.append(svg, from, tag - from);
        from = end;
        const auto classes = attributeValue(element, "class");
        if (element.size() < 2 || !std::isalpha(static_cast<unsigned char>(element[1])) || !classes) {
            out += element;
            continue;
        }
        std::string declarations;
        std::stringstream names(element.substr(classes->first, classes->second - classes->first));
        std::string name;
        while (names >> name) {
            if (const auto rule = rules.find(name); rule != rules.end())
                declarations += rule->second;
        }
        if (!declarations.empty()) {
            if (const auto style = attributeValue(element, "style"))
                element.insert(style->first, declarations);
            else
                element.insert(classes->second + 1, " style=\"" + declarations + "\"");
        }
        out += element;
    }
    out.append(svg, from, std::string::npos);
    return out;
}

// Pictures decoded from data URIs lately, by their URI: application icons
// share one shadow picture.
static constexpr size_t kDataUriImages = 8;

namespace {

class DecodedImageAsset final : public skresources::ImageAsset
{
public:
    explicit DecodedImageAsset(sk_sp<SkImage> image)
        : m_image(std::move(image))
    {
    }

    bool isMultiFrame() override { return false; }
    sk_sp<SkImage> getFrame(float) override { return m_image; }

private:
    sk_sp<SkImage> m_image;
};

class SharedDataUris final : public skresources::ResourceProviderProxyBase
{
public:
    SharedDataUris()
        : ResourceProviderProxyBase(skresources::DataURIResourceProviderProxy::Make(
                  nullptr, skresources::ImageDecodeStrategy::kPreDecode))
    {
    }

    sk_sp<skresources::ImageAsset> loadImageAsset(const char path[], const char name[],
                                                  const char id[]) const override
    {
        if (!name || std::strncmp(name, "data:", 5) != 0)
            return ResourceProviderProxyBase::loadImageAsset(path, name, id);
        const std::string_view uri(name);
        {
            std::lock_guard lock(mutex());
            auto& images = decoded();
            for (auto it = images.begin(); it != images.end(); ++it) {
                if (it->first == uri) {
                    images.splice(images.begin(), images, it);
                    return sk_make_sp<DecodedImageAsset>(it->second);
                }
            }
        }
        const sk_sp<skresources::ImageAsset> asset = ResourceProviderProxyBase::loadImageAsset(path, name, id);
        sk_sp<SkImage> image = asset ? asset->getFrameData(0).image : nullptr;
        if (!image)
            return nullptr;
        std::lock_guard lock(mutex());
        auto& images = decoded();
        images.emplace_front(std::string(uri), image);
        if (images.size() > kDataUriImages)
            images.pop_back();
        return sk_make_sp<DecodedImageAsset>(std::move(image));
    }

private:
    static std::mutex& mutex()
    {
        static std::mutex mutex;
        return mutex;
    }

    // Most recently used first.
    static std::list<std::pair<std::string, sk_sp<SkImage>>>& decoded()
    {
        static std::list<std::pair<std::string, sk_sp<SkImage>>> images;
        return images;
    }
};

} // namespace

sk_sp<SkSVGDOM> loadSvg(sk_sp<SkData> data)
{
    if (!data)
        return nullptr;
    registerImageCodecs();
    const std::string text = prepareSvg(std::string(static_cast<const char*>(data->data()), data->size()));
    SkMemoryStream stream(text.data(), text.size(), false);
    // Icons carry their raster parts, such as shadows, as data URIs.
    return SkSVGDOM::Builder().setResourceProvider(sk_make_sp<SharedDataUris>()).make(stream);
}

// The Skia libraries this tree links are built by their own GN
// configuration, uninstrumented -- in the sanitizer builds too, where
// only first-party code is instrumented. SkTArray grows a poison-tracking
// member when its consumer is built with AddressSanitizer
// (SK_SANITIZE_ADDRESS, which GCC's -fsanitize=address predefines and -U
// cannot unset), changing the layout of every Skia class that carries
// one: SkSVGSVG is 840 bytes as Skia's own build lays it out, 848 as a
// sanitizer-built consumer would, and this file's viewBox read landed one
// byte past the allocation for exactly that reason. The vendored SkASAN.h
// carries the opt-out (SK_ASAN_UNINSTRUMENTED_SKIA, defined by
// tools/build.sh's sanitizer configuration and applied by
// scripts/skia-consumer-layout.patch); these assertions hold the
// boundary. If either fails, first-party code and the linked Skia
// libraries disagree about a type's size, and every member access through
// the disagreement is undefined behavior -- update the pin and these
// numbers together, consciously.
static_assert(sizeof(skia_private::TArray<sk_sp<SkSVGNode>>) == 16,
              "SkTArray must keep the uninstrumented Skia build's layout");
static_assert(sizeof(SkSVGSVG) == 840,
              "SkSVGSVG must keep the uninstrumented Skia build's layout");

sk_sp<SkImage> renderSvg(const sk_sp<SkSVGDOM>& svg, int size, const Color* tint, int height)
{
    const int width = size;
    if (height <= 0)
        height = size;
    if (!svg || width <= 0)
        return nullptr;
    sk_sp<SkSurface> surface = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(width, height));
    if (!surface)
        return nullptr;
    SkCanvas* canvas = surface->getCanvas();
    canvas->clear(SK_ColorTRANSPARENT);
    // The drawing fills the size it is drawn at, whatever size its file
    // declares: the view box, or the file's own size without one, fits centred,
    // keeping its aspect whatever the file asks.
    if (SkSVGSVG* root = svg->getRoot()) {
        const SkSVGLength fileWidth = root->getWidth();
        const SkSVGLength fileHeight = root->getHeight();
        const auto absolute = [](const SkSVGLength& length) {
            return length.value() > 0 && (length.unit() == SkSVGLength::Unit::kNumber
                                          || length.unit() == SkSVGLength::Unit::kPX);
        };
        if (!root->getViewBox().has_value() && absolute(fileWidth) && absolute(fileHeight))
            root->setViewBox(SkRect::MakeWH(fileWidth.value(), fileHeight.value()));
        root->setPreserveAspectRatio(SkSVGPreserveAspectRatio());
        root->setWidth(SkSVGLength(100, SkSVGLength::Unit::kPercentage));
        root->setHeight(SkSVGLength(100, SkSVGLength::Unit::kPercentage));
    }
    svg->setContainerSize(SkSize::Make(SkScalar(width), SkScalar(height)));
    if (tint) {
        // A single-colour glyph takes the colour wherever it has coverage.
        SkPaint paint;
        paint.setColorFilter(SkColorFilters::Blend(tint->argb(), SkBlendMode::kSrcIn));
        canvas->saveLayer(nullptr, &paint);
        svg->render(canvas);
        canvas->restore();
    } else {
        svg->render(canvas);
    }
    return surface->makeImageSnapshot();
}

} // namespace tilanux::ui
