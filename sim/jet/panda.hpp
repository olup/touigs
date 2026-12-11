#pragma once

#include "game.hpp"
#include "panda_asset.hpp"

#include <Jet.hpp>

#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace mousse::panda {

using mousse::Frame;
using mousse::Point;
using mousse::size;

constexpr int frame_ms = 1'000 / asset::fps;
constexpr uint16_t backdrop = 0xc715;

enum class Clip { idle, eat, dance, sleepy, grumpy };
using Pose = int16_t[std::size(asset::ends)][12];

inline const Pose& pose_at(Clip clip, unsigned frame) {
    switch (clip) {
        case Clip::idle: return asset::idle[frame % std::size(asset::idle)];
        case Clip::eat: return asset::eat[frame % std::size(asset::eat)];
        case Clip::dance: return asset::dance[frame % std::size(asset::dance)];
        case Clip::sleepy: return asset::sleepy[frame % std::size(asset::sleepy)];
        case Clip::grumpy: return asset::grumpy[std::min<size_t>(frame, std::size(asset::grumpy) - 1)];
    }
    std::abort();
}

inline int eye_height(const int16_t* vertex, Clip clip) {
    const int x = std::abs(vertex[0]);
    const int y = vertex[1];
    // The eye opening and pupil share this region on the pinned panda mesh.
    // Move the seam duplicates together so the surrounding fur still meets it.
    if (vertex[2] == 163 && x >= 31 && x <= 101 && y >= 171 && y <= 226) {
        constexpr int eye_center_x = 66;
        constexpr int eye_center_y = 195;
        if (clip == Clip::sleepy) return eye_center_y - 4 + (y - eye_center_y) / 5;
        if (clip == Clip::grumpy) return eye_center_y + (y - eye_center_y) / 2 + (x - eye_center_x) / 3;
    }
    return y;
}

class Panda {
public:
    Panda() {
        camera_.setPosition(0, 20, -755);
        camera_.setRotation(5, 0, 0);
        camera_.setFOV(50, size);
        camera_.nearPlane = 16;
        camera_.farPlane = 2'000;
        scene_.setCamera(&camera_);
        scene_.setBackcolor(backdrop);
        scene_.setClearBuffer(true);
        scene_.setDirectionalLight(&sun_);
        scene_.setAmbientLight(&ambient_);
        mesh_.vertices.reserve(std::size(asset::vertices));
        mesh_.triangles.reserve(std::size(asset::triangles));
        for (const auto& vertex : asset::vertices) {
            mesh_.addVertex({{}, {vertex[3] * Renderer::FIXED_POINT_SCALE / asset::fixed,
                                  vertex[4] * Renderer::FIXED_POINT_SCALE / asset::fixed}});
        }
        // Reflecting glTF's Z axis flips the triangle winding.
        for (const auto& face : asset::triangles) {
            mesh_.addTriangle(face[0], face[2], face[1], &fur_);
        }
        mesh_.setPosition(0, -25, 0);
        scene_.addObject(&mesh_);
    }

    const Frame& draw(Clip clip, unsigned frame, Point tilt) {
        const auto& pose = pose_at(clip, frame);
        if (&pose != previous_) {
            int index = 0;
            for (unsigned part = 0; part < std::size(asset::ends); ++part) {
                const auto& matrix = pose[part];
                for (; index < asset::ends[part]; ++index) {
                    const auto& v = asset::vertices[index];
                    const int y = eye_height(v, clip);
                    const auto apply = [&](int row) {
                        return (matrix[row] * v[0] + matrix[row + 1] * y +
                                matrix[row + 2] * v[2] + matrix[row + 3] * asset::units) / asset::fixed;
                    };
                    mesh_.vertices[index].position = {apply(0), apply(4) - 205, -apply(8)};
                }
            }
            mesh_.computeFlatNormals();
            mesh_.calculateBoundingBox();
            previous_ = &pose;
        }
        mesh_.setRotation(tilt.y / 6, 4 + tilt.x / 5, -tilt.x / 7);
        scene_.render();
        return frame_;
    }

private:
    Frame frame_{};
    uint16_t depth_[ZBUFFER_STRIDE(size) * size]{};
    Renderer::Camera camera_;
    Renderer::DirectionalLight sun_{{-140, 50, 0}, {255, 255, 255}, 140};
    Renderer::AmbientLight ambient_{{165, 165, 165}};
    Renderer::Texture atlas_{asset::atlas, asset::atlas, asset::pixels};
    Renderer::Material fur_{0xffff, &atlas_};
    Renderer::Object mesh_;
    Renderer::Scene scene_{frame_.data(), depth_, size, size};
    const Pose* previous_ = nullptr;
};

} // namespace mousse::panda
