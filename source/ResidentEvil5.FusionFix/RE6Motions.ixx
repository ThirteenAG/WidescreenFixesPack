module;

#include <stdafx.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <thread>

export module RE6Motions;

import MotionMath;

// The Resident Evil 6 animations behind MAIN.RE6Movement, read from the player's own copy of that game.
//
// The installed game is found through Steam's list of libraries. Its archives hold the motion list of the player's
// moves and the model whose skeleton they were made for. A list for a Resident Evil 5 character is built in memory
// from both: the rotations of the spine, arms and fingers carry over, the hips scale with the height of the character,
// and the legs are solved again for the character's own bones. Nothing is written to disk.

namespace
{
    using namespace MotionMath;
    namespace fs = std::filesystem;
    using Bytes = std::vector<uint8_t>;

    template<typename T> T Read(const Bytes& data, size_t offset)
    {
        T value{};
        if (offset <= data.size() && sizeof(T) <= data.size() - offset)
            std::memcpy(&value, data.data() + offset, sizeof(T));
        return value;
    }

    // Decompression of a zlib stream (RFC 1950 and 1951), the archives' only method
    class Inflater
    {
    public:
        static bool Run(const Bytes& in, size_t size, Bytes& out)
        {
            Inflater inflater{ in };
            out.clear();
            out.reserve(size);
            return in.size() > 6 && inflater.Blocks(out) && out.size() == size;
        }

    private:
        struct Codes
        {
            uint16_t count[16] = {};
            uint16_t symbol[288] = {};

            void Build(const uint8_t* lengths, int symbols)
            {
                std::fill(std::begin(count), std::end(count), uint16_t(0));
                for (int i = 0; i < symbols; i++)
                    count[lengths[i]]++;
                count[0] = 0;
                uint16_t first[16] = {};
                for (int i = 1; i < 15; i++)
                    first[i + 1] = first[i] + count[i];
                for (int i = 0; i < symbols; i++)
                    if (lengths[i])
                        symbol[first[lengths[i]]++] = uint16_t(i);
            }
        };

        const Bytes& in;
        size_t position = 2; // after the zlib header
        uint32_t held = 0;
        int heldBits = 0;
        bool failed = false;

        explicit Inflater(const Bytes& data) : in(data)
        {
        }

        uint32_t Bits(int count)
        {
            while (heldBits < count)
            {
                if (position >= in.size())
                {
                    failed = true;
                    return 0;
                }
                held |= uint32_t(in[position++]) << heldBits;
                heldBits += 8;
            }
            const uint32_t value = held & ((1u << count) - 1);
            held >>= count;
            heldBits -= count;
            return value;
        }

        int Symbol(const Codes& codes)
        {
            int code = 0, first = 0, index = 0;
            for (int length = 1; length < 16; length++)
            {
                code |= int(Bits(1));
                const int count = codes.count[length];
                if (code - count < first)
                    return codes.symbol[index + code - first];
                index += count;
                first = (first + count) << 1;
                code <<= 1;
            }
            failed = true;
            return 0;
        }

        bool Compressed(Bytes& out, const Codes& literals, const Codes& distances)
        {
            static constexpr uint16_t LengthBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
            static constexpr uint8_t LengthBits[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
            static constexpr uint16_t DistanceBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
            while (!failed)
            {
                int symbol = Symbol(literals);
                if (symbol < 256)
                {
                    out.push_back(uint8_t(symbol));
                    continue;
                }
                if (symbol == 256)
                    return !failed;
                symbol -= 257;
                if (symbol >= 29)
                    return false;
                const size_t length = LengthBase[symbol] + Bits(LengthBits[symbol]);
                const int distanceCode = Symbol(distances);
                if (distanceCode >= 30)
                    return false;
                const size_t distance = DistanceBase[distanceCode] + Bits(distanceCode < 2 ? 0 : distanceCode / 2 - 1);
                if (distance > out.size() || out.size() + length > out.capacity())
                    return false;
                for (size_t i = 0; i < length; i++)
                    out.push_back(out[out.size() - distance]);
            }
            return false;
        }

        bool Blocks(Bytes& out)
        {
            bool last = false;
            while (!last && !failed)
            {
                last = Bits(1) != 0;
                const uint32_t type = Bits(2);
                if (type == 0)
                {
                    held = 0;
                    heldBits = 0;
                    const size_t length = Read<uint16_t>(in, position);
                    position += 4;
                    if (position + length > in.size())
                        return false;
                    out.insert(out.end(), in.begin() + position, in.begin() + position + length);
                    position += length;
                    continue;
                }
                if (type == 3)
                    return false;
                uint8_t lengths[320] = {};
                Codes literals, distances;
                if (type == 1)
                {
                    std::fill(lengths, lengths + 144, uint8_t(8));
                    std::fill(lengths + 144, lengths + 256, uint8_t(9));
                    std::fill(lengths + 256, lengths + 280, uint8_t(7));
                    std::fill(lengths + 280, lengths + 288, uint8_t(8));
                    literals.Build(lengths, 288);
                    std::fill(lengths, lengths + 30, uint8_t(5));
                    distances.Build(lengths, 30);
                }
                else
                {
                    static constexpr uint8_t Order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
                    const int literalCount = int(Bits(5)) + 257, distanceCount = int(Bits(5)) + 1, codeCount = int(Bits(4)) + 4;
                    if (literalCount > 286 || distanceCount > 30)
                        return false;
                    for (int i = 0; i < codeCount; i++)
                        lengths[Order[i]] = uint8_t(Bits(3));
                    Codes codes;
                    codes.Build(lengths, 19);
                    std::fill(std::begin(lengths), std::end(lengths), uint8_t(0));
                    for (int i = 0; i < literalCount + distanceCount && !failed;)
                    {
                        const int symbol = Symbol(codes);
                        if (symbol < 16)
                        {
                            lengths[i++] = uint8_t(symbol);
                            continue;
                        }
                        if (symbol == 16 && i == 0)
                            return false;
                        const uint8_t value = symbol == 16 ? lengths[i - 1] : uint8_t(0);
                        int repeat = symbol == 16 ? 3 + int(Bits(2)) : symbol == 17 ? 3 + int(Bits(3)) : 11 + int(Bits(7));
                        if (i + repeat > literalCount + distanceCount)
                            return false;
                        while (repeat--)
                            lengths[i++] = value;
                    }
                    literals.Build(lengths, literalCount);
                    distances.Build(lengths + literalCount, distanceCount);
                }
                if (failed || !Compressed(out, literals, distances))
                    return false;
            }
            return !failed;
        }
    };

    // One file of an archive; type is the resource class's hash
    Bytes FromArchive(const fs::path& archive, std::string_view name, uint32_t type)
    {
        std::ifstream file(archive, std::ios::binary);
        Bytes header(8);
        if (!file.read(reinterpret_cast<char*>(header.data()), 8) || std::memcmp(header.data(), "ARC", 4) != 0)
            return {};
        const uint32_t count = Read<uint16_t>(header, 6);
        Bytes table(size_t(count) * 80);
        if (!file.read(reinterpret_cast<char*>(table.data()), std::streamsize(table.size())))
            return {};
        for (uint32_t i = 0; i < count; i++)
        {
            const size_t entry = size_t(i) * 80;
            auto text = reinterpret_cast<const char*>(table.data() + entry);
            if (std::string_view(text, strnlen(text, 64)) != name || Read<uint32_t>(table, entry + 64) != type)
                continue;
            constexpr size_t Limit = 64u << 20;
            const size_t packed = Read<uint32_t>(table, entry + 68), size = Read<uint32_t>(table, entry + 72) & 0x1FFFFFFF;
            if (packed > Limit || size > Limit)
                return {};
            Bytes data(packed), out;
            file.seekg(Read<uint32_t>(table, entry + 76));
            if (!file.read(reinterpret_cast<char*>(data.data()), std::streamsize(packed)) || !Inflater::Run(data, size, out))
                return {};
            return out;
        }
        return {};
    }

    constexpr auto ArcFolder = L"nativePC\\arc\\DX9";
    constexpr auto MotionArc = L"PlayerBase.arc";
    constexpr auto ModelArc = L"MenuChris.arc";

    // Steam's libraries: the "path" lines of libraryfolders.vdf
    fs::path FindGame()
    {
        wchar_t steam[MAX_PATH] = {};
        DWORD size = sizeof(steam);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, steam, &size) != ERROR_SUCCESS)
            return {};
        std::vector<fs::path> libraries{ steam };
        std::ifstream file(fs::path(steam) / L"steamapps" / L"libraryfolders.vdf");
        for (std::string line; std::getline(file, line);)
        {
            std::vector<std::string> words;
            for (size_t i = 0; i < line.size(); i++)
            {
                if (line[i] != '"')
                    continue;
                std::string word;
                for (i++; i < line.size() && line[i] != '"'; i++)
                {
                    if (line[i] == '\\' && i + 1 < line.size())
                        i++;
                    word += line[i];
                }
                words.push_back(std::move(word));
            }
            if (words.size() == 2 && words[0] == "path")
                libraries.push_back(fs::path(std::u8string(words[1].begin(), words[1].end())));
        }
        for (auto& library : libraries)
        {
            std::error_code error;
            auto game = library / L"steamapps" / L"common" / L"Resident Evil 6";
            if (fs::exists(game / ArcFolder / MotionArc, error) && fs::exists(game / ArcFolder / ModelArc, error))
                return game;
        }
        return {};
    }

    // Joint ids shared by the characters of both games
    enum Joint : uint8_t
    {
        Root = 0, Waist = 1, Chest = 2, Neck = 3, HandR = 8, HandL = 13, ForearmR = 7, ForearmL = 12, Pelvis = 15,
        ThighR = 16, KneeR, AnkleR, ToeR, ThighL, KneeL, AnkleL, ToeL, FirstFinger = 24, Joints = 56, Path = 255
    };

    struct Skeleton
    {
        bool present[Joints] = {};
        uint8_t parent[Joints] = {};
        Vec offset[Joints];
        std::vector<uint8_t> order; // parents first
    };

    struct Value
    {
        Quat q; // a position is in x, y, z
        Vec Position() const { return { q.x, q.y, q.z }; }
    };

    struct Track
    {
        uint8_t joint = 0, usage = 0; // 0 rotation, 1 position, 3 and 4 the path's rotation and position
        bool rotation = true;
        std::vector<Value> frames;
    };

    struct Motion
    {
        uint32_t frames = 0;
        int32_t loop = 0;
        std::vector<Track> tracks;
    };

    constexpr uint32_t MotionListType = 0x76820D81;
    constexpr uint32_t ModelType = 0x58A15856;

    // The keys of a track as one value per frame
    bool Expand(const Bytes& data, size_t track, uint32_t frames, Track& out)
    {
        const uint8_t type = data[track];
        out.usage = data[track + 1];
        out.joint = data[track + 3];
        const size_t size = Read<uint32_t>(data, track + 8), keys = Read<uint32_t>(data, track + 12);
        const size_t range = Read<uint32_t>(data, track + 32);
        if (keys > data.size() || size > data.size() - keys)
            return false;

        std::vector<std::pair<uint32_t, Quat>> list; // frames to the next key, value
        auto scaled = [&](const int* c, int count)
        {
            float v[4] = {};
            const int bits = type == 4 ? 16 : type == 5 ? 8 : type == 7 ? 7 : type == 14 ? 11 : type == 15 ? 9 : 14;
            const float top = float((1 << bits) - 16);
            for (int i = 0; i < count; i++)
                v[i] = Read<float>(data, range + i * 4) * float(c[i] - 8) / top + Read<float>(data, range + 16 + i * 4);
            return Quat{ v[0], v[1], v[2], v[3] };
        };
        // Two components: the rotation's axis and w
        auto single = [&](int a, int w)
        {
            float v[4] = {};
            const int axis = type - 11;
            constexpr float top = float((1 << 14) - 16);
            v[axis] = Read<float>(data, range + axis * 4) * float(a - 8) / top + Read<float>(data, range + 16 + axis * 4);
            v[3] = Read<float>(data, range + 12) * float(w - 8) / top + Read<float>(data, range + 28);
            return Quat{ v[0], v[1], v[2], v[3] };
        };

        out.rotation = !(type == 1 || type == 3 || type == 4 || type == 5);
        const uint8_t* p = data.data() + keys;
        switch (type)
        {
        case 1:
        case 2:
            list.push_back({ 0, { Read<float>(data, track + 16), Read<float>(data, track + 20), Read<float>(data, track + 24), type == 2 ? Read<float>(data, track + 28) : 0.0f } });
            break;
        case 3:
            for (size_t o = 0; o + 16 <= size; o += 16)
                list.push_back({ Read<uint32_t>(data, keys + o + 12), { Read<float>(data, keys + o), Read<float>(data, keys + o + 4), Read<float>(data, keys + o + 8), 0.0f } });
            break;
        case 4:
            for (size_t o = 0; o + 8 <= size; o += 8)
            {
                int c[3] = { Read<uint16_t>(data, keys + o), Read<uint16_t>(data, keys + o + 2), Read<uint16_t>(data, keys + o + 4) };
                list.push_back({ Read<uint16_t>(data, keys + o + 6) & 0xFFu, scaled(c, 3) });
            }
            break;
        case 5:
            for (size_t o = 0; o + 4 <= size; o += 4)
            {
                int c[3] = { p[o], p[o + 1], p[o + 2] };
                list.push_back({ p[o + 3], scaled(c, 3) });
            }
            break;
        case 6:
            for (size_t o = 0; o + 8 <= size; o += 8)
            {
                const uint64_t v = Read<uint64_t>(data, keys + o);
                float c[4];
                for (int i = 0; i < 4; i++)
                {
                    int part = int(v >> (14 * (3 - i))) & 0x3FFF;
                    c[i] = float(part > 8191 ? part - 16384 : part) / 4095.0f;
                }
                list.push_back({ uint32_t(v >> 56), { c[0], c[1], c[2], c[3] } });
            }
            break;
        case 7:
            for (size_t o = 0; o + 4 <= size; o += 4)
            {
                const uint32_t v = Read<uint32_t>(data, keys + o);
                int c[4] = { int(v >> 21) & 127, int(v >> 14) & 127, int(v >> 7) & 127, int(v) & 127 };
                list.push_back({ v >> 28, scaled(c, 4) });
            }
            break;
        case 11:
        case 12:
        case 13:
            for (size_t o = 0; o + 4 <= size; o += 4)
            {
                const uint32_t v = Read<uint32_t>(data, keys + o);
                list.push_back({ v >> 28, single(int(v) & 0x3FFF, int(v >> 14) & 0x3FFF) });
            }
            break;
        case 14:
            for (size_t o = 0; o + 6 <= size; o += 6)
            {
                const int a = Read<uint16_t>(data, keys + o), b = Read<uint16_t>(data, keys + o + 2), w = Read<uint16_t>(data, keys + o + 4);
                int c[4] = { a & 2047, (a >> 11) << 6 | (b & 63), (b >> 6) << 1 | (w & 1), (w >> 1) & 2047 };
                list.push_back({ uint32_t(w) >> 12, scaled(c, 4) });
            }
            break;
        case 15:
            for (size_t o = 0; o + 5 <= size; o += 5)
            {
                int c[4] = { p[o] << 1 | (p[o + 1] & 1), (p[o + 1] >> 1) << 2 | (p[o + 2] & 3), (p[o + 2] >> 2) << 3 | (p[o + 3] & 7), (p[o + 3] >> 3) << 4 | (p[o + 4] & 15) };
                list.push_back({ uint32_t(p[o + 4]) >> 4, scaled(c, 4) });
            }
            break;
        default:
            return false;
        }
        if (list.empty())
            return false;

        out.frames.resize(frames);
        size_t key = 0;
        uint32_t start = 0;
        for (uint32_t f = 0; f < frames; f++)
        {
            while (key + 1 < list.size() && f >= start + list[key].first)
                start += list[key++].first;
            Quat value = list[key].second;
            if (key + 1 < list.size() && list[key].first)
            {
                const float t = float(f - start) / float(list[key].first);
                const Quat& next = list[key + 1].second;
                if (out.rotation)
                    value = value.Unit().Towards(next.Unit(), t);
                else
                    value = { value.x + (next.x - value.x) * t, value.y + (next.y - value.y) * t, value.z + (next.z - value.z) * t, 0.0f };
            }
            out.frames[f].q = out.rotation ? value.Unit() : value;
        }
        return true;
    }

    bool ReadMotion(const Bytes& list, uint32_t index, Motion& motion)
    {
        const size_t entry = Read<uint32_t>(list, 8 + index * 4);
        if (index >= Read<uint16_t>(list, 6) || !entry)
            return false;
        const size_t tracks = Read<uint32_t>(list, entry);
        const uint32_t count = Read<uint32_t>(list, entry + 4);
        const uint32_t frames = Read<uint32_t>(list, entry + 8);
        if (!frames || frames > 2000 || count > 1000 || tracks + size_t(count) * 36 > list.size())
            return false;
        motion.frames = motion.frames ? motion.frames : frames;
        for (uint32_t i = 0; i < count; i++)
        {
            Track track;
            const uint8_t joint = list[tracks + i * 36 + 3];
            if (joint >= Joints && joint != Path)
                continue;
            if (!Expand(list, tracks + i * 36, frames, track))
                return false;
            motion.tracks.push_back(std::move(track));
        }
        return true;
    }

    bool ReadSkeleton(const Bytes& model, Skeleton& skeleton)
    {
        const uint32_t count = Read<uint16_t>(model, 6);
        const size_t joints = Read<uint32_t>(model, 0x24);
        if (std::memcmp(model.data(), "MOD", 4) != 0 || !count || count > 255 || joints + count * 24 > model.size())
            return false;
        for (uint32_t i = 0; i < count; i++)
        {
            const size_t joint = joints + i * 24;
            const uint8_t id = model[joint], parent = model[joint + 1];
            if (id >= Joints || (parent != 0xFF && parent >= count))
                continue;
            skeleton.present[id] = true;
            skeleton.parent[id] = parent == 0xFF ? uint8_t(0xFF) : model[joints + parent * 24];
            skeleton.offset[id] = { Read<float>(model, joint + 12), Read<float>(model, joint + 16), Read<float>(model, joint + 20) };
        }
        return true;
    }

    // Parents first; false when a joint the conversion needs is missing
    bool Sort(Skeleton& skeleton)
    {
        bool placed[Joints] = {};
        skeleton.order.clear();
        for (bool more = true; more;)
        {
            more = false;
            for (uint8_t id = 0; id < Joints; id++)
            {
                const uint8_t parent = skeleton.parent[id];
                if (!skeleton.present[id] || placed[id] || (parent != 0xFF && (parent >= Joints || !placed[parent])))
                    continue;
                placed[id] = more = true;
                skeleton.order.push_back(id);
            }
        }
        for (uint8_t id = 0; id < FirstFinger; id++)
        {
            if (!placed[id] && id != 9 && id != 14) // the weapons' joints aren't used
                return false;
        }
        return true;
    }

    struct Pose
    {
        bool hasRotation[Joints] = {}, hasPosition[Joints] = {}, hasPathRotation = false, hasPath = false;
        Quat rotation[Joints], pathRotation;
        Vec position[Joints], path;
        // Worked out: the joints in the character's space
        Quat world[Joints];
        Vec place[Joints];

        void Load(const Motion& motion, uint32_t frame)
        {
            for (auto& track : motion.tracks)
            {
                auto& value = track.frames[std::min<size_t>(frame, track.frames.size() - 1)];
                if (track.joint == Path)
                {
                    if (track.usage == 3)
                        hasPathRotation = true, pathRotation = value.q;
                    else if (track.usage == 4)
                        hasPath = true, path = value.Position();
                }
                else if (track.usage == 0)
                    hasRotation[track.joint] = true, rotation[track.joint] = value.q;
                else if (track.usage == 1)
                    hasPosition[track.joint] = true, position[track.joint] = value.Position();
            }
        }

        void Place(const Skeleton& skeleton)
        {
            for (auto id : skeleton.order)
            {
                const uint8_t parent = skeleton.parent[id];
                const Quat local = hasRotation[id] ? rotation[id] : Quat{};
                if (parent == 0xFF)
                {
                    world[id] = local;
                    place[id] = hasPosition[id] ? position[id] : skeleton.offset[id];
                    continue;
                }
                world[id] = world[parent] * local;
                place[id] = world[parent].Rotate(skeleton.offset[id]) + place[parent];
            }
        }
    };

    struct Leg
    {
        Joint thigh, knee, ankle, toe;
    };
    constexpr Leg Legs[2] = { { ThighR, KneeR, AnkleR, ToeR }, { ThighL, KneeL, AnkleL, ToeL } };

    // One frame for the character's skeleton. The hands are kept relative to the neck and the feet are placed from the
    // toes in these motions; the character's own lists have the hands relative to the forearms
    Pose Retarget(const Motion& motion, uint32_t frame, const Skeleton& from, const Skeleton& to)
    {
        Pose p;
        p.Load(motion, frame);
        p.Place(from);
        const float scale = to.offset[Root].y / from.offset[Root].y;

        Pose out;
        for (uint8_t id = 0; id < Joints; id++)
        {
            const bool leg = id >= ThighR && id <= ToeL;
            if (leg || id == Root || id == 9 || id == 14 || !p.hasRotation[id])
                continue;
            out.hasRotation[id] = true;
            out.rotation[id] = p.rotation[id];
        }
        for (auto [hand, forearm] : { std::pair{ HandR, ForearmR }, std::pair{ HandL, ForearmL } })
        {
            if (p.hasRotation[hand])
                out.rotation[hand] = (p.world[forearm].Inverse() * p.world[Neck] * p.rotation[hand]).Unit();
        }
        if (p.hasRotation[Root])
            out.hasRotation[Root] = true, out.rotation[Root] = p.rotation[Root];
        if (p.hasPosition[Root])
            out.hasPosition[Root] = true, out.position[Root] = p.position[Root] * scale;
        if (p.hasPath)
            out.hasPath = true, out.path = { p.path.x * scale, p.path.y, p.path.z * scale };
        out.hasPathRotation = p.hasPathRotation;
        out.pathRotation = p.pathRotation;
        out.Place(to);

        for (auto& leg : Legs)
        {
            if (!p.hasPosition[leg.toe] || !p.hasRotation[leg.toe])
                continue;
            const Quat ankleTurn = p.hasRotation[leg.ankle] ? p.rotation[leg.ankle] : Quat{};
            const Quat foot = p.rotation[leg.toe] * ankleTurn;
            const Vec ankleFrom = p.position[leg.toe] - foot.Rotate(from.offset[leg.toe]);
            const Vec hip = out.place[leg.thigh], ankle = ankleFrom * scale;
            const float upper = to.offset[leg.knee].Length(), lower = to.offset[leg.ankle].Length();
            const Vec reach = ankle - hip, along = reach.Unit();
            const float length = std::clamp(reach.Length(), std::fabs(upper - lower) + 0.05f, upper + lower - 0.05f);
            const Vec target = hip + along * length;
            Vec bend = p.place[leg.knee] - p.place[leg.thigh];
            bend = bend - along * bend.Dot(along);
            bend = bend.Length() > 1e-3f ? bend.Unit() : out.world[Pelvis].Rotate({ 0, 0, 1 });
            const float a = (upper * upper + length * length - lower * lower) / (2.0f * length);
            const Vec knee = hip + along * a + bend * std::sqrt(std::max(0.0f, upper * upper - a * a));

            Quat thigh = p.world[leg.thigh];
            thigh = Arc(thigh.Rotate(to.offset[leg.knee]).Unit(), (knee - hip).Unit()) * thigh;
            out.hasRotation[leg.thigh] = out.hasRotation[leg.ankle] = out.hasRotation[leg.toe] = out.hasPosition[leg.toe] = true;
            out.rotation[leg.thigh] = (out.world[Pelvis].Inverse() * thigh).Unit();
            out.rotation[leg.ankle] = ankleTurn;
            out.rotation[leg.toe] = p.rotation[leg.toe];
            out.position[leg.toe] = target + foot.Rotate(to.offset[leg.toe]);
        }
        return out;
    }

    template<typename T> void Put(Bytes& data, size_t offset, T value)
    {
        std::memcpy(data.data() + offset, &value, sizeof(T));
    }

    void Align(Bytes& data)
    {
        data.resize((data.size() + 15) & ~size_t(15));
    }

    enum class State { Idle, Loading, Ready, Failed };
    std::atomic<State> Loaded{ State::Idle };
    Skeleton Source;
}

export namespace RE6Motions
{
    enum Move : uint32_t
    {
        Lie, DiveForward, DiveBack, DiveLeft, DiveRight, Slide, SlideStand, GetUp,
        RollLeft, RollRight, CrawlForward, CrawlBack, CrawlLeft, CrawlRight, TurnLeft, TurnRight, MoveCount
    };

    struct List
    {
        std::vector<uint8_t> data;           // a motion list as the game loads it, its offsets turned into addresses
        float movingFrames[MoveCount] = {};  // the frame at which a move has covered most of its way
    };

    // The character's joints as the game keeps them: id, the parent's index and the place in the parent's space
    struct RestJoint
    {
        uint8_t id = 0, parent = 0xFF;
        float offset[3] = {};
    };

    bool Installed()
    {
        static const bool installed = !FindGame().empty();
        return installed;
    }
}

namespace
{
    using namespace RE6Motions;

    // Entries of the player's list of moves; an entry's upper body is the next one, or that of lying where it has none
    constexpr uint32_t SourceEntry[MoveCount] = { 164, 190, 192, 194, 196, 200, 208, 198, 168, 170, 174, 172, 176, 178, 186, 188 };
    Motion SourceMotions[MoveCount];

    bool LoadSource()
    {
        const auto folder = FindGame() / ArcFolder;
        const auto list = FromArchive(folder / MotionArc, "soft\\chara\\pl\\pl0000\\motsoft\\pl0000BhA", MotionListType);
        const auto model = FromArchive(folder / ModelArc, "data\\chara\\pl\\pl0200\\model\\pl0200", ModelType);
        if (list.size() < 0x1000 || model.size() < 0x1000 || std::memcmp(list.data(), "LMT", 4) != 0 || Read<uint16_t>(list, 4) != 67)
            return false;
        if (!ReadSkeleton(model, Source) || !Sort(Source))
            return false;
        for (uint32_t i = 0; i < MoveCount; i++)
        {
            const uint32_t entry = SourceEntry[i];
            if (!ReadMotion(list, entry, SourceMotions[i]))
                return false;
            const bool own = Read<uint32_t>(list, 8 + (entry + 1) * 4) != 0;
            if (!ReadMotion(list, own ? entry + 1 : SourceEntry[Lie] + 1, SourceMotions[i]))
                return false;
            // The turns are played for their steps only: the character turns with the aim
            if (i == TurnLeft || i == TurnRight)
                std::erase_if(SourceMotions[i].tracks, [](const Track& track) { return track.joint == Path; });
        }
        return true;
    }

    uint64_t Pack(const Quat& q)
    {
        uint64_t value = 0;
        const float c[4] = { q.x, q.y, q.z, q.w };
        for (int i = 0; i < 4; i++)
            value |= uint64_t(uint32_t(int(std::lround(std::clamp(c[i], -1.0f, 1.0f) * 4095.0f))) & 0x3FFF) << (14 * (3 - i));
        return value;
    }

    // Writes one motion: rotations as 14 bit quaternions and positions as floats, one key per frame
    void Write(Bytes& out, size_t entry, const std::vector<Pose>& poses, bool loops, float& movingFrames)
    {
        const uint32_t frames = uint32_t(poses.size());
        struct Output
        {
            uint8_t joint, usage;
            bool rotation;
            Quat first;
            std::vector<Quat> values;
        };
        std::vector<Output> tracks;
        auto add = [&](uint8_t joint, uint8_t usage, bool rotation, auto get)
        {
            Output track{ joint, usage, rotation, get(poses[0]), {} };
            track.values.reserve(frames);
            for (auto& pose : poses)
            {
                Quat value = get(pose);
                if (rotation && !track.values.empty() && value.Dot(track.values.back()) < 0.0f)
                    value = { -value.x, -value.y, -value.z, -value.w };
                track.values.push_back(value);
            }
            tracks.push_back(std::move(track));
        };
        auto asQuat = [](const Vec& v) { return Quat{ v.x, v.y, v.z, 1.0f }; };
        for (uint8_t id = 0; id < Joints; id++)
        {
            if (poses[0].hasRotation[id])
                add(id, 0, true, [id](const Pose& p) { return p.rotation[id]; });
            if (poses[0].hasPosition[id])
                add(id, 1, false, [&, id](const Pose& p) { return asQuat(p.position[id]); });
        }
        if (poses[0].hasPathRotation)
            add(Path, 3, true, [](const Pose& p) { return p.pathRotation; });
        if (poses[0].hasPath)
            add(Path, 4, false, [&](const Pose& p) { return asQuat(p.path); });

        Align(out);
        const size_t table = out.size();
        out.resize(table + tracks.size() * 32);
        for (size_t i = 0; i < tracks.size(); i++)
        {
            auto& track = tracks[i];
            Align(out);
            const size_t keys = out.size(), header = table + i * 32;
            for (uint32_t f = 0; f < frames; f++)
            {
                const uint32_t next = f + 1 < frames ? 1 : 0;
                const size_t at = out.size();
                if (track.rotation)
                {
                    out.resize(at + 8);
                    Put(out, at, Pack(track.values[f]) | uint64_t(next) << 56);
                }
                else
                {
                    out.resize(at + 16);
                    Put(out, at, track.values[f]);
                    Put(out, at + 12, next);
                }
            }
            const bool thigh = track.usage == 0 && (track.joint == ThighR || track.joint == ThighL);
            out[header] = track.rotation ? 6 : 9;
            out[header + 1] = track.usage;
            out[header + 2] = thigh ? 42 : 0; // the leg is bent to the toe's place
            out[header + 3] = track.joint;
            Put(out, header + 4, 1.0f);
            Put(out, header + 8, uint32_t(out.size() - keys));
            Put(out, header + 12, uint32_t(keys));
            Put(out, header + 16, track.first);
        }
        Align(out);
        const size_t events = out.size();
        out.resize(events + 16);
        Put(out, events + 4, frames);

        const auto& last = poses.back();
        Put(out, entry, uint32_t(table));
        Put(out, entry + 4, uint32_t(tracks.size()));
        Put(out, entry + 8, frames);
        Put(out, entry + 12, loops ? 0 : -1);
        if (last.hasPath)
            Put(out, entry + 16, last.path);
        Put(out, entry + 32, last.hasPathRotation ? last.pathRotation : Quat{});
        for (size_t block : { size_t(0x70), size_t(0xB8) })
        {
            Put(out, entry + block, 1u);
            Put(out, entry + block + 4, uint32_t(events));
        }

        movingFrames = 0.0f;
        const float whole = last.path.Length();
        for (uint32_t f = 0; f < frames && last.hasPath && whole > 1.0f; f++)
        {
            if ((last.path - poses[f].path).Length() > whole * 0.08f)
                movingFrames = float(f);
        }
    }

    void Relocate(Bytes& data)
    {
        const uint32_t base = uint32_t(reinterpret_cast<uintptr_t>(data.data()));
        auto turn = [&](size_t offset) { Put(data, offset, Read<uint32_t>(data, offset) + base); };
        for (uint32_t i = 0; i < MoveCount; i++)
        {
            const size_t entry = Read<uint32_t>(data, 8 + i * 4), tracks = Read<uint32_t>(data, entry);
            const uint32_t count = Read<uint32_t>(data, entry + 4);
            for (uint32_t j = 0; j < count; j++)
                turn(tracks + j * 32 + 12);
            turn(entry);
            turn(entry + 0x74);
            turn(entry + 0xBC);
            turn(8 + i * 4);
        }
    }
}

export namespace RE6Motions
{
    // Reads the motions on a thread of their own; true once they are there
    bool Ready()
    {
        auto idle = State::Idle;
        if (Installed() && Loaded.compare_exchange_strong(idle, State::Loading))
        {
            std::thread([]
            {
                Loaded = LoadSource() ? State::Ready : State::Failed;
            }).detach();
        }
        return Loaded == State::Ready;
    }

    // The moves for a character's skeleton; characters with the same one share the list. Null when the skeleton isn't
    // a human player's
    const List* For(const std::vector<RestJoint>& joints)
    {
        static std::vector<std::pair<std::vector<float>, std::unique_ptr<List>>> lists;
        Skeleton skeleton;
        std::vector<float> shape;
        for (auto& joint : joints)
        {
            if (joint.id >= Joints || skeleton.present[joint.id])
                continue;
            skeleton.present[joint.id] = true;
            skeleton.parent[joint.id] = joint.parent < joints.size() ? joints[joint.parent].id : uint8_t(0xFF);
            skeleton.offset[joint.id] = { joint.offset[0], joint.offset[1], joint.offset[2] };
            shape.insert(shape.end(), { float(joint.id), joint.offset[0], joint.offset[1], joint.offset[2] });
        }
        for (auto& [known, list] : lists)
        {
            if (known == shape)
                return list.get();
        }
        std::unique_ptr<List> list;
        if (Sort(skeleton))
        {
            list = std::make_unique<List>();
            auto& data = list->data;
            data.resize(16 + MoveCount * 4);
            Align(data);
            const size_t entries = data.size();
            data.resize(entries + MoveCount * 0xC0);
            std::memcpy(data.data(), "LMT", 4);
            Put(data, 4, uint16_t(51));
            Put(data, 6, uint16_t(MoveCount));
            for (uint32_t i = 0; i < MoveCount; i++)
            {
                std::vector<Pose> poses;
                poses.reserve(SourceMotions[i].frames);
                for (uint32_t f = 0; f < SourceMotions[i].frames; f++)
                    poses.push_back(Retarget(SourceMotions[i], f, Source, skeleton));
                const bool loops = i == Lie || i >= CrawlForward;
                Put(data, 8 + i * 4, uint32_t(entries + i * 0xC0));
                Write(data, entries + i * 0xC0, poses, loops, list->movingFrames[i]);
            }
            Relocate(data);
        }
        lists.emplace_back(std::move(shape), std::move(list));
        return lists.back().second.get();
    }
}
