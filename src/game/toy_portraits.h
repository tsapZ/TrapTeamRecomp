#pragma once

// The game's own pictures of the Skylanders for the portal menu (toy_portraits.cpp).

#include <cstdint>
#include <filesystem>
#include <memory>

namespace skylanders {
struct FigureImage;
}

namespace trapteamrecomp {

// Reads the collection screens' cards (and the HUD portraits from the character scenes, for ids
// without a card) and the element symbols and gold coin in the background and gives them to the
// portal menu (SetFigureImageProvider, SetArtImageProvider).
// `rom_dir` is the game's folder (rom/).
void InstallToyPortraits(const std::filesystem::path& rom_dir);

// A figure's picture, null while the pictures are being read or when there is none.
std::shared_ptr<const skylanders::FigureImage> PortraitOf(uint16_t id, uint16_t variant);

}  // namespace trapteamrecomp
