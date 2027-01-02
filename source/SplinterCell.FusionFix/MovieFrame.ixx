module;

#include <stdafx.h>
#include <algorithm>

export module MovieFrame;

export namespace SCMovie
{
    struct Frame
    {
        float x = 0.0f, y = 0.0f, width = 0.0f, height = 0.0f;
        float left = 0.0f, top = 0.0f, right = 1.0f, bottom = 1.0f;
    };

    // Only these editions keep the outer 56 rows black through the last frame.
    inline bool HasPadding(const char* path)
    {
        static constexpr struct Movie
        {
            const char* name;
            DWORD size;
        } movies[] = {
            { "0_0_2_Training.bik", 27489012 },
            { "1_1_0Tbilisi_Osprey.bik", 39326804 },
            { "1_2_1DefenseMinistry.bik", 25347272 },
            { "1_3_2CaspianOilRefinery.bik", 31417172 },
            { "2_1_0CIA.bik", 38900788 },
            { "2_1_0CIA_Osprey.bik", 42770316 },
            { "2_2_1_Kalinatek.bik", 34323800 },
            { "4_1_1ChineseEmbassy.bik", 31213912 },
            { "4_1_1ChineseEmbassy_Osprey.bik", 41208348 },
            { "4_2_1_Abattoir.bik", 27310008 },
            { "4_3_0ChineseEmbassy.bik", 14089656 },
            { "5_1_1_PresidentialPalace.bik", 23833164 },
            { "5_1_1_PresidentialPalace_Osprey.bik", 27479152 },
            { "Logos.bik", 1085296 },
            { "Sam&Shara.bik", 44423104 },
        };
        const std::string_view file(path);
        const auto name = file.substr(file.find_last_of("/\\") + 1).data();
        for (const auto& movie : movies)
        {
            if (_stricmp(name, movie.name) == 0)
            {
                WIN32_FILE_ATTRIBUTE_DATA data{};
                return GetFileAttributesExA(path, GetFileExInfoStandard, &data) &&
                    data.nFileSizeHigh == 0 && data.nFileSizeLow == movie.size;
            }
        }
        return false;
    }

    inline Frame Layout(int width, int height, int videoWidth, int videoHeight, int mode, bool padded)
    {
        Frame frame;
        if (width <= 0 || height <= 0 || videoWidth <= 0 || videoHeight <= 0)
            return frame;

        const float areaWidth = mode == 0 ? std::min(float(width), float(height) * 4.0f / 3.0f) : float(width);
        const float areaHeight = mode == 0 ? std::min(float(height), float(width) * 3.0f / 4.0f) : float(height);

        if (mode != 0 && padded && videoWidth == 640 && videoHeight == 480)
        {
            frame.top = 56.0f / videoHeight;
            frame.bottom = 1.0f - frame.top;
            videoHeight -= 112;
        }
        const float aspect = float(videoWidth) / float(videoHeight);
        frame.width = std::min(areaWidth, areaHeight * aspect);
        frame.height = std::min(areaHeight, areaWidth / aspect);
        frame.x = (float(width) - frame.width) * 0.5f;
        frame.y = (float(height) - frame.height) * 0.5f;
        return frame;
    }
}
