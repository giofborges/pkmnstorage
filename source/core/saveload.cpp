// Save detection and dispatch. Add new generation adapters here.
#include <algorithm>

#include "core/save.hpp"
#include "core/save3ds.hpp"

namespace core {
namespace {

bool isBlank(const Bytes& d) {
    if (d.empty()) return true;
    const u8 first = d[0];
    if (first != 0x00 && first != 0xFF) return false;
    return std::all_of(d.begin(), d.end(), [first](u8 b) { return b == first; });
}

bool isGen3(const Bytes& d) {
    return d.size() >= 0x20000 && d.size() <= 0x20010 &&
           (rd32(&d[0xFF8]) == 0x08012025u || rd32(&d[0xE000 + 0xFF8]) == 0x08012025u);
}

// International releases only. TODO(offsets): Japanese and Korean layouts.
GameId detectGameBoy(const Bytes& d) {
    if (d.size() < 0x8000 || d.size() > 0x8040) return GameId::Unknown;
    u8 sum = 0;
    for (std::size_t i = 0x2598; i <= 0x3522; ++i) sum = static_cast<u8>(sum + d[i]);
    if (static_cast<u8>(~sum) == d[0x3523]) return GameId::Gen1VC;
    auto sum16 = [&d](std::size_t from, std::size_t to) {
        u16 s = 0;
        for (std::size_t i = from; i <= to; ++i) s = static_cast<u16>(s + d[i]);
        return s;
    };
    const u16 gs = sum16(0x2009, 0x2D68), c = sum16(0x2009, 0x2B82);
    if ((gs && gs == rd16(&d[0x2D69])) || (c && c == rd16(&d[0x2D0D]))) return GameId::Gen2VC;
    return GameId::Unknown;
}

LoadResult fail(SaveState s, GameId g, const char* msg) {
    LoadResult r;
    r.state = s;
    r.game = g;
    r.message = msg;
    return r;
}

}  // namespace

LoadResult loadSave(Bytes data, GameId hint) {
    if (isBlank(data))
        return fail(SaveState::Blank, hint,
                    "No save data yet. Start the game, receive your first Pokemon, save, then come back.");

    if (const Layout3ds* layout = layoutForSize(data.size())) {
        // Paired versions share a layout; keep the exact title when we know it.
        GameId game = layout->game;
        const int gen = gameInfo(game).generation;
        if (hint != GameId::Unknown && gameInfo(hint).generation == gen) game = hint;
        auto blocks = readBlockTable(data);
        if (blocks.empty())
            return fail(SaveState::Corrupt, game,
                        "The save footer is missing. If this is a new game, save in-game once first.");
        if (countBadBlocks(data, blocks, gen) != 0)
            return fail(SaveState::Corrupt, game,
                        "Checksums do not match, so nothing will be written. Restore a good backup.");
        LoadResult r;
        r.save = std::make_unique<Save3ds>(std::move(data), *layout, game, std::move(blocks));
        r.game = game;
        r.state = r.save->state();
        if (r.state == SaveState::NoStarter)
            r.message = "No Pokemon yet. Play until you receive your starter, save, then come back to edit.";
        else
            r.message = r.save->readOnlyReason();
        return r;
    }

    if (isGen3(data))
        // TODO(gen3): section rotation, substructure crypto, PK3 codec.
        return fail(SaveState::NotImplemented, GameId::Gen3, "Gen 3 save recognised. Editing is not implemented yet.");

    const GameId gb = detectGameBoy(data);
    if (gb != GameId::Unknown)
        // TODO(gen1/2): PK1/PK2 codecs and box banks.
        return fail(SaveState::NotImplemented, gb, "Game Boy save recognised. Editing is not implemented yet.");

    if (data.size() >= 0x80000 && data.size() <= 0x80100)
        // TODO(gen4/5): block footers and CRC tables; pkcrypto already handles PK4/PK5.
        return fail(SaveState::NotImplemented, hint, "DS save recognised. Editing is not implemented yet.");

    if (hint == GameId::SwordShield || (data.size() >= 0x160000 && data.size() <= 0x1B0000))
        // TODO(gen8): SCBlock container (XOR pad + SHA-256) for revisions up to
        // 1.3; core/pkcrypto.hpp already handles PK8 entities.
        return fail(SaveState::NotImplemented, GameId::SwordShield,
                    "Looks like a Sword / Shield save. Its container format is not implemented yet.");

    if (hint != GameId::Unknown && gameInfo(hint).generation <= 2)
        return fail(SaveState::Blank, hint, "No valid save yet. Play until your first save, then come back.");

    return fail(SaveState::Unrecognized, hint, "This file is not a supported save.");
}

}  // namespace core
