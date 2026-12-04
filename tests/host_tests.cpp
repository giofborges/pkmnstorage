// Desktop tests for core/. Run: make -C tests run   (any C++17 compiler)
// Optional: host_tests <path to a real XY/ORAS/SM/USUM "main"> verifies the
// footer table, checksums and a byte exact round trip on your own save.
#include <cstdio>
#include <cstring>
#include <memory>

#include "core/bank.hpp"
#include "core/events.hpp"
#include "core/gamedata.hpp"
#include "core/legality.hpp"
#include "core/pkcrypto.hpp"
#include "core/save3ds.hpp"
#include "core/session.hpp"

using namespace core;

static int failures = 0;
#define CHECK(x)                                                        \
    do {                                                                \
        if (!(x)) {                                                     \
            ++failures;                                                 \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x);    \
        }                                                               \
    } while (0)

static Pokemon sample(PkFormat f = PkFormat::PK6) {
    u8 d[kStored] = {};
    wr32(d + 0x00, 0x12345678);  // EC
    wr16(d + 0x08, 25);          // species
    wr16(d + 0x0C, 1234);        // TID
    wr16(d + 0x0E, 4321);        // SID
    wr32(d + 0x18, 0xCAFEBABE);  // PID
    d[0x14] = 9;                 // ability
    wr16(d + 0x5A, 84);          // move 1
    utf8ToUtf16("Tester", d + 0xB0, 13);
    d[0xD4] = 14;
    d[0xD5] = 6;
    d[0xD6] = 1;
    wr16(d + 0xDA, 6);
    d[0xDC] = 4;
    Pokemon p = Pokemon::fromDecrypted(f, d, kStored);
    p.refreshChecksum();
    return p;
}

// A synthetic save with a valid footer table. It exercises the code paths, not
// the real game offsets.
static Bytes fakeSave(std::size_t size, bool withStarter) {
    Bytes d(size, 0);
    const std::size_t footer = size - 0x200;
    wr32(&d[footer + 0x10], 0x42454546);
    // One block covering everything below the last 0x400 bytes.
    const u32 len = static_cast<u32>(size - 0x400);
    wr32(&d[footer + 0x14], len);
    const Layout3ds* l = layoutForSize(size);
    d[l->party + 6 * kParty] = withStarter ? 1 : 0;
    if (withStarter) sample().toEncrypted(&d[l->party], kParty);
    wr16(&d[footer + 0x1A], gameInfo(l->game).generation == 6 ? crc16Ccitt(d.data(), len) : crc16Invert(d.data(), len));
    return d;
}

static void testChecksums() {
    const u8 text[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(crc16Ccitt(text, 9) == 0x29B1);
    CHECK(crc16Invert(text, 9) == 0xB4C8);
}

static void testCrypto() {
    for (const EntityLayout& l : {kLayoutPk4, kLayoutPk5, kLayoutPk6, kLayoutPk8}) {
        for (unsigned sv = 0; sv < 32; ++sv) {
            Bytes a(l.partySize);
            for (std::size_t i = 0; i < a.size(); ++i) a[i] = static_cast<u8>(i * 7 + sv);
            wr32(a.data(), sv << 13);
            Bytes b = a;
            encryptEntity(b.data(), b.size(), l);
            CHECK(b != a);
            decryptEntity(b.data(), b.size(), l);
            CHECK(b == a);
        }
    }
}

static void testPokemon() {
    Pokemon p = sample();
    u8 enc[kStored];
    p.toEncrypted(enc, kStored);
    const Pokemon q = Pokemon::fromEncrypted(PkFormat::PK6, enc, kStored);
    CHECK(q.checksumValid());
    CHECK(q.species() == 25 && q.move(0) == 84 && q.otName() == "Tester");
    p.setShiny(true);
    CHECK(p.shiny());
    p.setShiny(false);
    CHECK(!p.shiny());
    for (int s = 0; s < StatCount; ++s) p.setEv(s, 999);
    CHECK(p.evTotal() == 510 && p.ev(HP) == 252);
    p.setIv(Spe, 31);
    CHECK(p.iv(Spe) == 31 && p.iv(Def) == 0 && p.iv(SpA) == 0);
}

static void testGrowth() {
    CHECK(experienceAt(2, 100) == 1000000);
    CHECK(experienceAt(1, 100) == 1250000);
    CHECK(experienceAt(3, 100) == 800000);
    CHECK(experienceAt(4, 100) == 1059860);
    CHECK(experienceAt(5, 100) == 600000);
    CHECK(experienceAt(6, 100) == 1640000);
}

static void testLoadStates() {
    CHECK(loadSave(Bytes()).state == SaveState::Blank);
    CHECK(loadSave(Bytes(0x65600, 0xFF)).state == SaveState::Blank);
    CHECK(loadSave(Bytes(123, 1)).state == SaveState::Unrecognized);
    const LoadResult none = loadSave(fakeSave(0x65600, false), GameId::Y);
    CHECK(none.state == SaveState::NoStarter && none.save && none.game == GameId::Y);
    Bytes broken = fakeSave(0x65600, true);
    broken[100] ^= 1;
    CHECK(loadSave(broken).state == SaveState::Corrupt);
    CHECK(!loadSave(broken).save);
}

static void testSession() {
    LoadResult r = loadSave(fakeSave(0x65600, true), GameId::X);
    CHECK(r.state == SaveState::Ready);
    if (!r.save) return;
    Bank bank;
    EditSession s(*r.save, bank);
    const SlotRef party{Area::Game, kPartyBox, 0}, box{Area::Game, 0, 0}, stored{Area::Bank, 0, 0};
    CHECK(!s.release(party).ok());
    CHECK(!s.swap(party, box).ok());
    CHECK(s.clone(party, box).ok());
    CHECK(s.swap(box, stored).ok());
    CHECK(s.get(box).empty() && s.get(stored).species() == 25);
    CHECK(!s.clone(stored, stored).ok());
    CHECK(s.saveDirty() && s.bankDirty());
    Bank copy;
    CHECK(copy.deserialize(bank.serialize()) && copy.get(0, 0).species() == 25);
    Bytes damaged = bank.serialize();
    damaged[20] ^= 1;
    CHECK(!copy.deserialize(damaged));
    CHECK(!s.put(box, sample(PkFormat::PK7)).ok());
    CHECK(s.addItem(0, 1, 5000).ok() && r.save->item(0, 0).count == 999);
    CHECK(s.setItemCount(0, 0, 0).ok() && r.save->item(0, 0).id == 0);
    CHECK(!s.addItem(4, 1, 1).ok());
    Bytes card(kWonderCard6Size, 0);
    wr16(card.data(), 42);
    WonderCard parsed;
    CHECK(parseWonderCard6(card, parsed) && parsed.id == 42);
    CHECK(s.injectWonderCard(card).ok() && !s.injectWonderCard(card).ok());
    CHECK(loadSave(r.save->serialize(), GameId::X).state == SaveState::Ready);
}

static void testReadOnly() {
    LoadResult r = loadSave(fakeSave(0x6CC00, true), GameId::UltraMoon);
    CHECK(r.save && !r.save->writable());
    if (!r.save) return;
    Bank bank;
    EditSession s(*r.save, bank);
    CHECK(!s.release({Area::Game, 0, 0}).ok());
    CHECK(s.clone({Area::Game, kPartyBox, 0}, {Area::Bank, 0, 0}).ok());
    CHECK(!s.saveDirty());
}

static void testLegality() {
    const Limits l{721, 621, 775, 191, 25};
    GameData d;
    Pokemon p = sample();
    CHECK(!checkLegality(p, l, d).illegal());
    p.setMove(1, 84);
    p.refreshChecksum();
    CHECK(checkLegality(p, l, d).illegal());
}

static int verifyRealSave(const char* path) {
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return 1;
    Bytes data(0x100000);
    data.resize(std::fread(data.data(), 1, data.size(), f));
    std::fclose(f);
    const LoadResult r = loadSave(data);
    std::printf("state %d: %s\n", static_cast<int>(r.state), r.message.c_str());
    if (!r.save) return 1;
    std::printf("trainer %s (%u), party %d\n", r.save->trainerName().c_str(), r.save->trainerId(), r.save->partyCount());
    for (int i = 0; i < r.save->partyCount(); ++i) {
        const Pokemon p = r.save->get(kPartyBox, i);
        std::printf("  species %u, level %u, checksum %s\n", p.species(), p.partyLevel(),
                    p.checksumValid() ? "ok" : "BAD");
    }
    const bool same = r.save->serialize() == data;
    std::printf("round trip: %s\n", same ? "byte exact" : "DIFFERS");
    return same ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc > 1) return verifyRealSave(argv[1]);
    testChecksums();
    testCrypto();
    testPokemon();
    testGrowth();
    testLoadStates();
    testSession();
    testReadOnly();
    testLegality();
    std::printf(failures ? "%d check(s) failed\n" : "all checks passed (%d failures)\n", failures);
    return failures ? 1 : 0;
}
