#pragma once
// The Mini-Gyro's upgrade (campaign_build.h), from the game's own files alone: the disc has a file for an upgraded one,
// airplanepf_minigyro_upgrade.db, that nothing uses, and the Fortune Hunters' paint for multiplayer. Stats, price, the
// larger paint and the pictures are the port's.
//
// As with the game's own upgraded planes, only the hull's paint, the names and the numbers differ from the normal plane.
// Wreck, sounds and scenes are shared with it.
#include <string>
#include <utility>
#include <vector>

#include "campaign_files.h"
#include "campaign_pictures.h"

namespace campaign {

class MiniGyro {
public:
    explicit MiniGyro(const Archive& airplanes);

    static constexpr char kNormal[] = "PF_Minigyro", kUpgraded[] = "PF_Minigyro_Upgrade", kSkin[] = "pf_minigyro_upgrade.tga";

    // the pictures of the hangar's upgrade screen, normal and upgraded, and the upgraded one's name sign: the texture
    // formats are those of like
    using Named = std::vector<std::pair<std::string, Bytes>>;
    Named Drawings(const Pictures& stock, const Bytes& page_like, const Bytes& sign_like) const;

    // The files of the two planes. The hangar loads the pictures with the plane that is on the stand, so both have them all:
    // right after the purchase it is still the normal one's
    Bytes File(bool upgraded, const Named& drawings) const;

    static void Airplane(Table& db);
    static void Guns(Table& db);
    static void Projectiles(Table& db);

private:
    Picture Drawn(bool upgraded) const;

    Records records_;
    Bytes skin_;  // the upgraded one's
};

// the upgraded one's paint, as large as the normal one's: normal's details, the colours of team's paint, which is half as
// large, and the cards from the Devastator's
Picture MiniGyroPaint(const Picture& normal, const Picture& team, const Picture& devastator);

}  // namespace campaign
