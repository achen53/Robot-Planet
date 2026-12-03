#pragma once

#include "components.hpp"
#include <array>

namespace player_weapon_art {

    struct WeaponArt {
        WeaponType type;
        TEXTURE_ASSET_ID first_frame;

        // Positions measured on the 512 x 256 artwork canvas.
        vec2 mount_px;
        vec2 muzzle_px;

        // Recoil offsets: idle, fire03, fire02, fire01, recover.
        std::array<float, 5> recoil_px;

        float draw_width;
    };

    // Keep the grip and muzzle measurements centralized.
    inline const std::array<WeaponArt, 5>& artwork()
    {
        static const std::array<WeaponArt, 5> entries = { {
            {
                WeaponType::MachineGun,
                TEXTURE_ASSET_ID::WEAPON_MACHINE_GUN_IDLE,
                { 111.86f, 143.17f },
                { 384.91f, 144.90f },
                { 0.f, 2.f, 5.f, 3.f, 1.f },
                80.f
            },
            {
                WeaponType::Shotgun,
                TEXTURE_ASSET_ID::WEAPON_SHOTGUN_IDLE,
                { 111.94f, 142.98f },
                { 359.52f, 133.35f },
                { 0.f, 5.f, 12.f, 7.f, 2.f },
                80.f
            },
            {
                WeaponType::Sniper,
                TEXTURE_ASSET_ID::WEAPON_SNIPER_IDLE,
                { 111.90f, 142.94f },
                { 392.30f, 125.06f },
                { 0.f, 5.f, 12.f, 7.f, 2.f },
                92.f
            },
            {
                WeaponType::Cannon,
                TEXTURE_ASSET_ID::WEAPON_CANNON_IDLE,
                { 111.89f, 143.01f },
                { 343.24f, 143.54f },
                { 0.f, 9.f, 22.f, 12.f, 4.f },
                90.f
            },
            {
                WeaponType::Sprayer,
                TEXTURE_ASSET_ID::WEAPON_SPRAYER_IDLE,
                { 111.54f, 142.77f },
                { 348.58f, 148.76f },
                { 0.f, 5.f, 12.f, 7.f, 2.f },
                84.f
            }
        } };

        return entries;
    }

    // Select the animation frame using the existing 195 ms timer.
    inline TEXTURE_ASSET_ID frame(
        WeaponType type, float remaining_ms)
    {
        int offset = 0;

        if (remaining_ms > 160.f)
            offset = 1;
        else if (remaining_ms > 115.f)
            offset = 2;
        else if (remaining_ms > 75.f)
            offset = 3;
        else if (remaining_ms > 0.f)
            offset = 4;

        for (const auto& art : artwork()) {
            if (art.type == type) {
                return static_cast<TEXTURE_ASSET_ID>(
                    static_cast<int>(art.first_frame) + offset
                    );
            }
        }

        // Preserve all original Gun animation frames.
        static constexpr std::array<TEXTURE_ASSET_ID, 5> gun = {
            TEXTURE_ASSET_ID::BLASTER_IDLE,
            TEXTURE_ASSET_ID::BLASTER_FIRE_03,
            TEXTURE_ASSET_ID::BLASTER_FIRE_02,
            TEXTURE_ASSET_ID::BLASTER_FIRE_01,
            TEXTURE_ASSET_ID::BLASTER_RECOVER
        };

        return gun[offset];
    }

    // Select the icon representing the weapon on the ground.
    inline TEXTURE_ASSET_ID pickup(WeaponType type)
    {
        for (const auto& art : artwork()) {
            if (art.type == type) {
                return static_cast<TEXTURE_ASSET_ID>(
                    static_cast<int>(art.first_frame) + 5
                    );
            }
        }

        // Use the dedicated framed artwork for the Gun pickup.
        if (type == WeaponType::Gun)
            return TEXTURE_ASSET_ID::WEAPON_GUN_PICKUP;

        // Unsupported weapon types retain their default appearance.
        return TEXTURE_ASSET_ID::TEXTURE_COUNT;
    }

    // Retrieve the grip and muzzle for a specific animation frame.
    inline bool getLayout(
        TEXTURE_ASSET_ID texture,
        vec2& mount_px,
        vec2& muzzle_px,
        float& draw_width)
    {
        for (const auto& art : artwork()) {

            const int index =
                static_cast<int>(texture) -
                static_cast<int>(art.first_frame);

            if (index < 0 || index >= 5)
                continue;

            mount_px = art.mount_px;

            // Match the barrel's position during visual recoil.
            muzzle_px = art.muzzle_px -
                vec2(art.recoil_px[index], 0.f);

            draw_width = art.draw_width;

            return true;
        }

        return false;
    }
}