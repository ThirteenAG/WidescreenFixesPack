module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module ZonePicture;

import ComVars;

namespace ZonePicture
{
    // Red, green and blue as cubic curves
    constexpr float ConsoleCurves[][3][3] =
    {
        { { 0.0069f, -0.0548f, 1.0478f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f } },
        { { -1.2348f, 1.561f, 0.6738f }, { -1.2058f, 1.5434f, 0.6624f }, { -1.2058f, 1.5434f, 0.6624f } },
        { { -1.1025f, 1.2904f, 0.8121f }, { -1.0659f, 1.2534f, 0.8125f }, { -0.9751f, 1.0215f, 0.9536f } },
    };

    // How a zone's finished picture is toned: its flags and values in the console version, where the PC version's
    // maps have others or none
    struct Settings
    {
        std::wstring_view szLevel;
        float location[3];
        bool bToneMapping;
        bool bGlow;
        bool bColorShift;
        float fGrayLevel;
        float fSunGlassOffset;
        float fBurnout;
        float fAdaptationTime;
        float fBloomIntensity;
        float fBloomBias;
        float fGlowThreshold;
        float fGlowIntensity;
        int nCurves;
    };

    constexpr Settings ConsoleZones[] =
    {
        { L"00_Training_B", { -314.0f, 3599.0f, 81.0f }, true, true, true, 0.8f, 0.0f, 5.0f, 0.08f, 0.4f, 0.0f, 0.2f, 5.0f, -1 },
        { L"00_Training_B", { -461.0f, 7297.6f, -809.0f }, true, true, true, 0.8f, 0.0f, 5.0f, 0.08f, 0.4f, 0.0f, 0.2f, 5.0f, -1 },
        { L"00_Training_B", { -463.0f, 7295.6f, -429.0f }, true, true, true, 0.8f, 0.0f, 5.0f, 0.08f, 0.4f, 0.0f, 0.2f, 5.0f, -1 },
        { L"03_okhotsk_01", { 1320.0f, -11596.0f, 744.0f }, true, true, true, 0.8f, 0.0f, 5.0f, 0.1f, 0.75f, 0.0f, 1.0f, 1.0f, -1 },
        { L"03_okhotsk_01", { -308.5f, -147.1f, 104.0f }, true, true, true, 1.0f, 0.0f, 5.0f, 0.1f, 0.4f, 0.0f, 1.0f, 1.0f, -1 },
        { L"03_okhotsk_01", { 2792.0f, -10880.0f, -1349.0f }, false, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 1.0f, 1.0f, -1 },
        { L"03_okhotsk_01", { 1460.0f, -8192.0f, -3806.0f }, true, true, true, 0.23f, 0.0f, 2.0f, 0.1f, 1.0f, 0.1f, 0.5f, 1.5f, -1 },
        { L"03_okhotsk_01", { 1664.0f, -10176.0f, -1330.0f }, false, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 1.0f, 1.0f, -1 },
        { L"03_okhotsk_01", { 858.0f, -4352.0f, -2321.0f }, true, true, true, 0.23f, 0.0f, 2.0f, 0.1f, 1.0f, 0.1f, 0.5f, 1.5f, -1 },
        { L"03_okhotsk_01", { -20472.3f, -159328.6f, -185322.5f }, false, true, false, 0.7f, 0.0f, 1.5f, 0.05f, 1.0f, 0.0f, 0.75f, 5.0f, -1 },
        { L"03_okhotsk_02", { -10095.1f, -9079.4f, -3228.0f }, true, true, true, 0.2f, 0.0f, 2.0f, 0.1f, 0.3f, 0.0f, 0.1f, 2.0f, -1 },
        { L"04_hotel", { 97149.4f, 0.0f, -113431.1f }, false, false, true, 0.23f, 0.0f, 1.5f, 0.05f, 4.0f, 0.0f, 0.75f, 0.5f, -1 },
        { L"05_cozumel_01", { -5705.5f, -4659.9f, -1229.5f }, true, true, true, 0.35f, 0.0f, 1.0f, 0.1f, 5.0f, 0.3f, 0.1f, 3.0f, 0 },
        { L"05_cozumel_01", { -2566.0f, -922.6f, -648.5f }, true, true, true, 0.19f, 0.0f, 0.45f, 0.1f, 2.0f, 0.3f, 0.15f, 3.0f, -1 },
        { L"05_cozumel_01", { -2790.0f, -2331.0f, 860.0f }, true, true, true, 0.2f, 0.0f, 1.0f, 0.1f, 2.0f, 0.2f, 0.2f, 2.0f, -1 },
        { L"05_cozumel_01", { -2987.0f, -742.0f, -728.0f }, true, true, true, 0.4f, 0.0f, 1.0f, 0.1f, 5.0f, 0.3f, 0.1f, 3.0f, 0 },
        { L"07_kinshasa00", { 8145.0f, 16128.0f, -426.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 6824.0f, 17808.0f, 98.0f }, true, true, true, 0.25f, 0.0f, 0.6f, 0.05f, 1.0f, 0.0f, 0.5f, 7.0f, -1 },
        { L"07_kinshasa00", { 8105.0f, 17230.6f, 1172.0f }, true, true, true, 0.24f, 0.0f, 0.6f, 0.05f, 1.0f, 0.0f, 0.5f, 7.0f, -1 },
        { L"07_kinshasa00", { 9424.0f, 14800.0f, 141.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa00", { 9568.0f, 16416.0f, 2224.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 8384.0f, 12608.0f, 1592.0f }, true, true, true, 0.22f, 0.0f, 0.6f, 0.05f, 1.0f, 0.0f, 0.5f, 7.0f, -1 },
        { L"07_kinshasa00", { 9438.0f, 13403.0f, 1588.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 7283.0f, 15225.0f, 1082.0f }, true, true, true, 0.22f, 0.0f, 0.6f, 0.05f, 1.0f, 0.0f, 0.5f, 7.0f, -1 },
        { L"07_kinshasa00", { 10064.0f, 16822.0f, 1832.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 9575.0f, 16032.0f, 1075.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 9720.0f, 15618.0f, 2105.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 11182.3f, 16303.0f, 1075.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 9656.0f, 12568.0f, 1560.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa00", { 9024.0f, 13880.0f, 1560.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 9431.0f, 17229.0f, 1089.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 8591.0f, 13757.0f, -329.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 11129.0f, 16781.0f, 784.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 7398.0f, 14616.0f, 104.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 7533.0f, 15136.0f, -462.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 10888.0f, 15728.0f, -427.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 8456.0f, 16720.0f, 3624.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 8863.0f, 17291.0f, 2825.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 9456.0f, 13936.0f, 1591.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 11000.0f, 12944.0f, 1560.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa00", { 7532.0f, 15090.0f, 100.0f }, false, false, true, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.8f, 3.0f, -1 },
        { L"07_kinshasa01", { -9447.3f, -628.0f, 862.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 8816.0f, 8384.0f, 78.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 200.0f, -2488.0f, 69.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 6256.0f, 3744.0f, 52.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 6723.0f, 6475.0f, 73.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 6672.0f, 14560.0f, 77.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { -14624.0f, 1126.0f, 760.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 7568.0f, 11498.0f, 93.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 9920.0f, 6352.0f, 104.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 3136.1f, 897.0f, 121.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { -751.0f, 2016.0f, 64.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 4080.0f, 2992.0f, 57.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 6432.0f, 7020.0f, 511.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 5104.0f, 2936.0f, 376.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 10031.0f, 8796.0f, 75.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { -614.0f, -3357.3f, 84.1f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 4994.0f, -87.1f, 75.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 9476.0f, 4634.0f, 440.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 7024.0f, 7280.0f, 503.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 7946.0f, 8802.0f, 84.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { -51953.0f, 65554.0f, 4630.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.05f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 10559.0f, 6430.0f, 46.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa01", { 8976.0f, 4633.0f, 440.0f }, true, true, true, 0.5f, 0.0f, 1.5f, 0.2f, 0.5f, 0.0f, 0.2f, 5.0f, -1 },
        { L"07_kinshasa02", { -13216.8f, -14593.6f, 285.0f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.2f, 0.8f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -6451.5f, -6388.3f, 342.4f }, true, true, true, 0.3f, 0.0f, 1.3f, 0.2f, 0.4f, 0.4f, 0.05f, 5.0f, 1 },
        { L"07_kinshasa02", { -2741.6f, -6928.8f, 448.2f }, true, true, true, 0.3f, 0.0f, 0.8f, 0.2f, 0.4f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -11241.3f, -7800.4f, 214.1f }, true, true, true, 0.3f, 0.0f, 1.3f, 0.2f, 0.4f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -11322.3f, -13555.4f, 214.1f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.2f, 0.8f, 0.4f, 0.05f, 5.0f, 2 },
        { L"07_kinshasa02", { -10491.1f, -5499.5f, 1097.7f }, true, true, true, 0.3f, 0.0f, 1.3f, 0.2f, 0.4f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -12477.7f, -546.3f, 342.4f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.2f, 0.8f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -5250.6f, -6348.8f, 416.2f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.2f, 0.8f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -5572.6f, -6405.8f, 416.2f }, true, true, true, 0.3f, 0.0f, 1.3f, 0.2f, 0.4f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -13987.3f, -9911.4f, 214.1f }, true, true, true, 0.25f, 0.0f, 1.5f, 0.2f, 0.8f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -7974.0f, -4719.0f, -98.0f }, true, true, true, 0.3f, 0.0f, 1.3f, 0.2f, 0.4f, 0.4f, 0.05f, 5.0f, -1 },
        { L"07_kinshasa02", { -11314.3f, -9575.4f, 214.1f }, true, true, true, 0.3f, 0.0f, 1.3f, 0.2f, 0.4f, 0.4f, 0.05f, 5.0f, -1 },
        { L"10_newyork_02", { -1224.0f, -946.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -999.0f, -1490.0f, -2608.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.7f, 0.3f, 0.0f, 0.25f, 1.5f, -1 },
        { L"10_newyork_02", { -1001.0f, -2077.0f, -2869.0f }, true, true, false, 0.2f, 0.0f, 5.0f, 0.7f, 0.6f, 0.0f, 0.2f, 2.0f, -1 },
        { L"10_newyork_02", { -1045.0f, -2518.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -1037.0f, -196.0f, -3060.0f }, true, true, true, 0.15f, 0.0f, 5.0f, 0.6f, 0.7f, 0.0f, 0.2f, 2.0f, -1 },
        { L"10_newyork_02", { -1447.0f, 337.0f, -3458.0f }, true, true, true, 0.23f, 0.0f, 5.0f, 0.05f, 0.3f, 0.0f, 0.2f, 3.2f, -1 },
        { L"10_newyork_02", { -1130.0f, -1400.0f, -2861.0f }, true, true, false, 0.2f, 0.0f, 4.0f, 0.05f, 0.5f, 0.0f, 0.1f, 0.8f, -1 },
        { L"10_newyork_02", { -872.0f, -1414.0f, -2898.0f }, true, true, false, 0.2f, 0.0f, 5.0f, 0.7f, 0.6f, 0.0f, 0.2f, 2.0f, -1 },
        { L"10_newyork_02", { -1365.0f, -2548.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -1399.0f, -1291.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -635.0f, -2302.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -659.0f, -1252.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -1423.0f, -2313.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -1407.0f, -1612.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -1024.0f, -1160.0f, -2897.0f }, true, true, false, 0.17f, 0.0f, 5.0f, 0.6f, 0.6f, 0.0f, 0.2f, 2.0f, -1 },
        { L"10_newyork_02", { -651.0f, -1595.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -1415.0f, -2099.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -698.0f, -2515.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
        { L"10_newyork_02", { -643.0f, -2120.0f, -2902.0f }, true, true, true, 0.16f, 0.0f, 4.0f, 0.09f, 0.5f, 0.0f, 0.2f, 1.8f, -1 },
    };

    // Sunglasses take the picture of the whole level instead of the zone's
    constexpr Settings ConsoleLevels[] =
    {
        { L"07_kinshasa00", {}, false, false, false, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.75f, 0.5f, -1 },
        { L"07_kinshasa01", {}, true, true, true, 0.28f, 0.0f, 0.7f, 0.3f, 0.5f, 0.0f, 0.2f, 1.0f, -1 },
        { L"07_kinshasa02", {}, false, false, false, 0.25f, 0.0f, 1.5f, 0.05f, 0.05f, 0.0f, 0.75f, 0.5f, -1 },
    };

    // Fog of the console version's zones
    struct Fog
    {
        std::wstring_view szLevel;
        float location[3];
        bool bGroundFog;
        uint32_t nDistanceColor;
        float fDistanceStart;
        float fDistanceEnd;
        uint8_t nDistanceDensity;
        uint32_t nGroundColor;
        float fGroundStart;
        float fGroundEnd;
        uint8_t nGroundDensity;
    };

    constexpr Fog ConsoleFog[] =
    {
        { L"01_intro", { 101434.3f, 1962.1f, -2216.0f }, false, 0x1C242A, 1.0f, 25000.0f, 220, 0x808080, 3000.0f, 8000.0f, 255 },
        { L"01_intro", { 107032.9f, -2020.4f, -3002.4f }, false, 0x1C242A, 1.0f, 25000.0f, 220, 0x808080, 600.0f, 8000.0f, 255 },
        { L"02_jail_01", { -1321.3f, -2835.0f, 2749.3f }, true, 0x303841, 100.0f, 2000.0f, 200, 0x303841, 3000.0f, 0.0f, 64 },
        { L"02_jail_01", { 650.8f, -1012.1f, 1312.0f }, false, 0x344342, 0.0f, 1400.0f, 200, 0x514E42, 1000.0f, 1675.0f, 50 },
        { L"02_jail_01", { -363.3f, 1429.4f, 1380.3f }, false, 0x394846, 0.0f, 2000.0f, 200, 0x514E42, 1000.0f, 1675.0f, 35 },
        { L"02_jail_01", { -1313.3f, -3215.0f, 3615.3f }, true, 0x38424B, 100.0f, 2000.0f, 146, 0x303841, 3000.0f, 0.0f, 128 },
        { L"02_jail_01", { -891.2f, 2714.5f, 940.3f }, true, 0x394846, 0.0f, 2000.0f, 64, 0x2D332B, 1500.0f, 0.0f, 180 },
        { L"02_jail_01", { -480.0f, -1555.0f, 1992.0f }, true, 0x303841, 100.0f, 2000.0f, 200, 0x303841, 3000.0f, 0.0f, 1 },
        { L"02_jail_01", { -441.0f, -1489.0f, 1280.0f }, true, 0x303841, 100.0f, 2000.0f, 200, 0x303841, 3000.0f, 0.0f, 1 },
        { L"03_okhotsk_01", { 1320.0f, -11596.0f, 744.0f }, true, 0x76838D, 500.0f, 2500.0f, 150, 0xA7B9BC, -1150.0f, -1470.0f, 140 },
        { L"03_okhotsk_01", { 2792.0f, -10880.0f, -1349.0f }, true, 0x76838D, 0.0f, 2900.0f, 180, 0xA7B9BC, -1150.0f, -1470.0f, 60 },
        { L"03_okhotsk_01", { 1460.0f, -8192.0f, -3806.0f }, true, 0x323F45, 256.0f, 2000.0f, 200, 0x0A1614, -2000.0f, -4000.0f, 230 },
        { L"03_okhotsk_01", { 1664.0f, -10176.0f, -1330.0f }, true, 0x76838D, 0.0f, 2900.0f, 180, 0xA7B9BC, -1150.0f, -1470.0f, 60 },
        { L"03_okhotsk_01", { 858.0f, -4352.0f, -2321.0f }, true, 0x323F45, 256.0f, 2000.0f, 200, 0x0A1614, -2000.0f, -4000.0f, 230 },
        { L"03_okhotsk_02", { -11572.1f, -2103.8f, -735.0f }, false, 0x516988, -256.0f, 4000.0f, 255, 0x5B7699, 0.0f, -1200.0f, 160 },
        { L"03_okhotsk_02", { -10095.1f, -9079.4f, -3228.0f }, true, 0x516988, 256.0f, 5000.0f, 220, 0x0A1614, 0.0f, 4000.0f, 255 },
        { L"05_cozumel_01", { -1238.1f, 995.3f, 2292.2f }, false, 0xC5CEE9, 1000.0f, 500000.0f, 200, 0x808080, 3000.0f, 8000.0f, 255 },
        { L"07_kinshasa00", { 8384.0f, 12608.0f, 1592.0f }, false, 0x8B5F2E, 0.0f, 2000.0f, 120, 0x808080, 1000.0f, 8000.0f, 120 },
        { L"07_kinshasa01", { -9447.3f, -628.0f, 862.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 8816.0f, 8384.0f, 78.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 200.0f, -2488.0f, 69.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 6256.0f, 3744.0f, 52.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 6723.0f, 6475.0f, 73.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 6672.0f, 14560.0f, 77.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { -14624.0f, 1126.0f, 760.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 7568.0f, 11498.0f, 93.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 9920.0f, 6352.0f, 104.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 3136.1f, 897.0f, 121.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { -751.0f, 2016.0f, 64.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 4080.0f, 2992.0f, 57.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 6432.0f, 7020.0f, 511.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 50 },
        { L"07_kinshasa01", { 10031.0f, 8796.0f, 75.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { -614.0f, -3357.3f, 84.1f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 4994.0f, -87.1f, 75.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 9476.0f, 4634.0f, 440.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 7024.0f, 7280.0f, 503.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 50 },
        { L"07_kinshasa01", { 7946.0f, 8802.0f, 84.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 10559.0f, 6430.0f, 46.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa01", { 8976.0f, 4633.0f, 440.0f }, true, 0x9D8B77, 2000.0f, 15000.0f, 100, 0x9D927D, -100.0f, 600.0f, 70 },
        { L"07_kinshasa02", { -13216.8f, -14593.6f, 285.0f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -6451.5f, -6388.3f, 342.4f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -2741.6f, -6928.8f, 448.2f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -11241.3f, -7800.4f, 214.1f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -11322.3f, -13555.4f, 214.1f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -10491.1f, -5499.5f, 1097.7f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -12477.7f, -546.3f, 342.4f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -5250.6f, -6348.8f, 416.2f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 200.0f, 800.0f, 32 },
        { L"07_kinshasa02", { -5572.6f, -6405.8f, 416.2f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 200.0f, 800.0f, 48 },
        { L"07_kinshasa02", { -13987.3f, -9911.4f, 214.1f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -7974.0f, -4719.0f, -98.0f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"07_kinshasa02", { -11314.3f, -9575.4f, 214.1f }, true, 0x9D8B77, 2000.0f, 5000.0f, 60, 0x95836A, 100.0f, 600.0f, 64 },
        { L"10_newyork_02", { -1224.0f, -946.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -999.0f, -1490.0f, -2608.0f }, false, 0x282E35, 15000.0f, 35000.0f, 196, 0x3E352D, 2000.0f, -3500.0f, 135 },
        { L"10_newyork_02", { -1001.0f, -2077.0f, -2869.0f }, false, 0x1B1F27, 18000.0f, 42000.0f, 200, 0x3C362F, 2000.0f, -3800.0f, 128 },
        { L"10_newyork_02", { -1045.0f, -2518.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -1037.0f, -196.0f, -3060.0f }, false, 0x2B2C39, 15000.0f, 40000.0f, 200, 0x484131, 2000.0f, -3800.0f, 128 },
        { L"10_newyork_02", { -1447.0f, 337.0f, -3458.0f }, true, 0x1E2331, 1.0f, 4000.0f, 254, 0x14120E, -1500.0f, -15000.0f, 254 },
        { L"10_newyork_02", { -1130.0f, -1400.0f, -2861.0f }, false, 0x262935, 25000.0f, 40000.0f, 196, 0x3D3425, 2000.0f, -3800.0f, 128 },
        { L"10_newyork_02", { -872.0f, -1414.0f, -2898.0f }, false, 0x2F3846, 25000.0f, 40000.0f, 196, 0x4A412D, 2000.0f, -3800.0f, 128 },
        { L"10_newyork_02", { -1365.0f, -2548.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -1399.0f, -1291.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -635.0f, -2302.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -659.0f, -1252.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -1423.0f, -2313.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -1407.0f, -1612.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -1024.0f, -1160.0f, -2897.0f }, false, 0x2E323D, 15000.0f, 40000.0f, 196, 0x4F4839, 2000.0f, -3800.0f, 128 },
        { L"10_newyork_02", { -651.0f, -1595.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -1415.0f, -2099.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -698.0f, -2515.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
        { L"10_newyork_02", { -643.0f, -2120.0f, -2902.0f }, false, 0x0D0F15, 20000.0f, 50000.0f, 196, 0x27C611, 6500.0f, -3300.0f, 255 },
    };

    // Lights that hang elsewhere in the console version, with another brightness, hue and saturation
    struct Light
    {
        float location[3];
        uint8_t color[3];
    };

    struct MovedLight
    {
        std::wstring_view szLevel;
        Light pc;
        Light console;
    };

    constexpr MovedLight MovedLights[] =
    {
        { L"05_cozumel_01", { { -3476.7f, -181.8f, -517.2f }, { 200, 24, 250 } }, { { -3536.7f, -244.5f, -330.2f }, { 80, 32, 200 } } },
    };

    // UObject, AActor and AZoneInfo members
    constexpr ptrdiff_t ObjectOuter = 0x18;
    constexpr ptrdiff_t ObjectClass = 0x24;
    constexpr ptrdiff_t ClassSuper = 0x2C;
    constexpr ptrdiff_t ActorLocation = 0x408;
    constexpr ptrdiff_t ActorLightColor = 0x624;
    constexpr ptrdiff_t ZoneFlags = 0x63C;
    constexpr ptrdiff_t ZoneGrayLevel = 0x6A8;
    constexpr ptrdiff_t ZoneBloomScale = 0x6C4;
    constexpr ptrdiff_t ZoneGlowThreshold = 0x6CC;
    constexpr ptrdiff_t ZoneGlowMotionBlend = 0x6D4;
    constexpr ptrdiff_t ZoneCurves = 0x8CC;
    constexpr ptrdiff_t ZoneFogDensity = 0x61F;
    constexpr ptrdiff_t ZoneFogDistances = 0x67C;
    constexpr ptrdiff_t ZoneFogColors = 0x87C;

    constexpr uint32_t DistanceFogFlag = 0x8;
    constexpr uint32_t GroundFogFlag = 0x20;
    constexpr uint32_t ColorShiftFlag = 0x1000;
    constexpr uint32_t ToneMappingFlag = 0x2000;
    constexpr uint32_t GlowFlag = 0x4000;

    const void* pZoneInfoClass = nullptr;
    const void* pLevelInfoClass = nullptr;
    const void* pLightClass = nullptr;
    const wchar_t* (__thiscall* GetObjectName)(const void* object) = nullptr;
    int (__thiscall* IsSaving)(const void* archive) = nullptr;
    const uint8_t* pRenderedZone = nullptr;

    bool IsA(const uint8_t* actor, const void* pClass)
    {
        for (auto type = *reinterpret_cast<uint8_t* const*>(actor + ObjectClass); type; type = *reinterpret_cast<uint8_t* const*>(type + ClassSuper))
        {
            if (type == pClass)
                return true;
        }
        return false;
    }

    void Apply(uint8_t* zone, const Settings& settings)
    {
        auto& flags = *reinterpret_cast<uint32_t*>(zone + ZoneFlags);
        flags &= ~(ColorShiftFlag | ToneMappingFlag | GlowFlag);
        flags |= (settings.bColorShift ? ColorShiftFlag : 0) | (settings.bToneMapping ? ToneMappingFlag : 0) | (settings.bGlow ? GlowFlag : 0);

        auto toneMapping = reinterpret_cast<float*>(zone + ZoneGrayLevel);
        toneMapping[0] = settings.fGrayLevel;
        toneMapping[1] = settings.fSunGlassOffset;
        toneMapping[2] = settings.fBurnout;
        toneMapping[3] = settings.fAdaptationTime;
        toneMapping[4] = settings.fBloomIntensity;
        toneMapping[5] = settings.fBloomBias;
        *reinterpret_cast<float*>(zone + ZoneBloomScale) = 1.0f;

        auto glow = reinterpret_cast<float*>(zone + ZoneGlowThreshold);
        glow[0] = settings.fGlowThreshold;
        glow[1] = settings.fGlowIntensity;

        if (settings.nCurves >= 0)
        {
            for (int i = 0; i < 3; i++)
                std::copy_n(ConsoleCurves[settings.nCurves][i], 3, reinterpret_cast<float*>(zone + ZoneCurves + i * 16));
        }
    }

    void Apply(uint8_t* zone, const Fog& fog)
    {
        auto& flags = *reinterpret_cast<uint32_t*>(zone + ZoneFlags);
        flags &= ~GroundFogFlag;
        flags |= DistanceFogFlag | (fog.bGroundFog ? GroundFogFlag : 0);

        zone[ZoneFogDensity] = fog.nDistanceDensity;
        zone[ZoneFogDensity + 1] = fog.nGroundDensity;

        auto distances = reinterpret_cast<float*>(zone + ZoneFogDistances);
        distances[0] = fog.fDistanceStart;
        distances[1] = fog.fDistanceEnd;
        distances[2] = fog.fGroundStart;
        distances[3] = fog.fGroundEnd;

        auto colors = reinterpret_cast<uint32_t*>(zone + ZoneFogColors);
        colors[0] = fog.nDistanceColor;
        colors[1] = fog.nGroundColor;
    }

    bool IsIn(const uint8_t* actor, std::wstring_view szLevel)
    {
        const std::wstring_view name = GetObjectName(*reinterpret_cast<const void* const*>(actor + ObjectOuter));
        return name.size() == szLevel.size() && _wcsnicmp(name.data(), szLevel.data(), name.size()) == 0;
    }

    bool IsAt(const uint8_t* actor, const float (&location)[3])
    {
        const auto position = reinterpret_cast<const float*>(actor + ActorLocation);
        return std::abs(position[0] - location[0]) < 1.0f && std::abs(position[1] - location[1]) < 1.0f && std::abs(position[2] - location[2]) < 1.0f;
    }

    bool MoveLight(uint8_t* light, Light MovedLight::* from, Light MovedLight::* to)
    {
        for (const auto& moved : MovedLights)
        {
            if (IsAt(light, (moved.*from).location) && IsIn(light, moved.szLevel))
            {
                std::copy_n((moved.*to).location, 3, reinterpret_cast<float*>(light + ActorLocation));
                if (std::equal(light + ActorLightColor, light + ActorLightColor + 3, (moved.*from).color))
                    std::copy_n((moved.*to).color, 3, light + ActorLightColor);
                return true;
            }
        }
        return false;
    }

    template <typename T, size_t N>
    void ApplyAt(uint8_t* zone, const T (&zones)[N])
    {
        for (const auto& settings : zones)
        {
            if (IsAt(zone, settings.location) && IsIn(zone, settings.szLevel))
                return Apply(zone, settings);
        }
    }

    void ApplyLevel(uint8_t* level)
    {
        for (const auto& settings : ConsoleLevels)
        {
            if (IsIn(level, settings.szLevel))
                return Apply(level, settings);
        }
    }

    // The members changed above
    constexpr uint32_t ChangedFlags = DistanceFogFlag | GroundFogFlag | ColorShiftFlag | ToneMappingFlag | GlowFlag;
    constexpr std::pair<ptrdiff_t, size_t> ChangedMembers[] =
    {
        { ZoneFogDensity, 2 },
        { ZoneFogDistances, 16 },
        { ZoneGrayLevel, ZoneGlowMotionBlend - ZoneGrayLevel },
        { ZoneFogColors, 8 },
        { ZoneCurves, 48 },
    };

    struct Original
    {
        uint32_t nFlags;
        std::array<uint8_t, 2 + 16 + ZoneGlowMotionBlend - ZoneGrayLevel + 8 + 48> members;
    };

    std::unordered_map<const uint8_t*, Original> Originals;

    void Swap(uint8_t* zone, Original& original)
    {
        auto& flags = *reinterpret_cast<uint32_t*>(zone + ZoneFlags);
        const auto nFlags = flags & ChangedFlags;
        flags = (flags & ~ChangedFlags) | original.nFlags;
        original.nFlags = nFlags;

        auto member = original.members.begin();
        for (const auto& [offset, size] : ChangedMembers)
            member = std::swap_ranges(zone + offset, zone + offset + size, member);
    }

    Original Read(const uint8_t* zone)
    {
        Original original{ *reinterpret_cast<const uint32_t*>(zone + ZoneFlags) & ChangedFlags };
        auto member = original.members.begin();
        for (const auto& [offset, size] : ChangedMembers)
            member = std::copy_n(zone + offset, size, member);
        return original;
    }

    SafetyHookInline shPostLoad{};
    void __fastcall PostLoad(uint8_t* actor, void* edx)
    {
        shPostLoad.unsafe_fastcall(actor, edx);

        if (IsA(actor, pLightClass))
        {
            MoveLight(actor, &MovedLight::pc, &MovedLight::console);
            return;
        }

        if (!IsA(actor, pZoneInfoClass))
            return;

        Originals.insert_or_assign(actor, Read(actor));

        if (IsA(actor, pLevelInfoClass))
            return ApplyLevel(actor);

        ApplyAt(actor, ConsoleZones);
        ApplyAt(actor, ConsoleFog);
    }

    // Saved games keep the PC version's values, so that they look right with either setting
    SafetyHookInline shSerialize{};
    void __fastcall Serialize(uint8_t* actor, void* edx, void* archive)
    {
        if (IsSaving(archive) && IsA(actor, pZoneInfoClass))
        {
            if (auto original = Originals.find(actor); original != Originals.end())
            {
                Swap(actor, original->second);
                shSerialize.unsafe_fastcall(actor, edx, archive);
                Swap(actor, original->second);
                return;
            }
        }

        if (IsSaving(archive) && IsA(actor, pLightClass) && MoveLight(actor, &MovedLight::console, &MovedLight::pc))
        {
            shSerialize.unsafe_fastcall(actor, edx, archive);
            MoveLight(actor, &MovedLight::pc, &MovedLight::console);
            return;
        }

        shSerialize.unsafe_fastcall(actor, edx, archive);
    }

    // The PC version always takes the technique that tones and tints
    const char* GetTechnique(const uint8_t* zone)
    {
        const auto flags = *reinterpret_cast<const uint32_t*>(zone + ZoneFlags);
        if (!(flags & ToneMappingFlag))
            return "ColorShift";
        return flags & ColorShiftFlag ? "ShiftToneMapping" : "FinalToneMapping";
    }
}

export void InitZonePicture()
{
    using namespace ZonePicture;

    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    auto engine = GetModuleHandle(L"Engine");
    pZoneInfoClass = GetProcAddress(engine, "?PrivateStaticClass@AZoneInfo@@0VUClass@@A");
    pLevelInfoClass = GetProcAddress(engine, "?PrivateStaticClass@ALevelInfo@@0VUClass@@A");
    pLightClass = GetProcAddress(engine, "?PrivateStaticClass@ALight@@0VUClass@@A");
    GetObjectName = reinterpret_cast<decltype(GetObjectName)>(GetProcAddress(GetModuleHandle(L"Core"), "?GetName@UObject@@QBEPBGXZ"));
    IsSaving = reinterpret_cast<decltype(IsSaving)>(GetProcAddress(GetModuleHandle(L"Core"), "?IsSaving@FArchive@@QAEHXZ"));
    shSerialize = safetyhook::create_inline(GetProcAddress(engine, "?Serialize@AActor@@UAEXAAVFArchive@@@Z"), Serialize);
    shPostLoad = safetyhook::create_inline(GetProcAddress(engine, "?PostLoad@AActor@@UAEXXZ"), PostLoad);

    // Sunglasses never turn tone mapping off, whatever the level itself says
    auto pattern = hook::module_pattern(engine, "C1 E8 0D 83 E0 01 3B C6 74 ? A1");
    injector::WriteMemory(pattern.get_first(), std::to_array<uint8_t>({ 0xB8, 0x01, 0x00, 0x00, 0x00, 0x90 }), true);
}

export void InitZonePictureTechnique()
{
    using namespace ZonePicture;

    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    auto pattern = hook::module_pattern(GetModuleHandle(L"D3DDrv"), "F3 0F 10 87 CC 08 00 00");
    static auto RenderedZoneHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        pRenderedZone = reinterpret_cast<const uint8_t*>(regs.edi);
    });

    // The console version mixes each frame's glow with the previous one, which settles at a weaker glow, and adds it to
    // the picture at twice the strength
    pattern = hook::module_pattern(GetModuleHandle(L"D3DDrv"), "F3 0F 10 80 D0 06 00 00 F3 0F 59 05");
    static auto GlowHook = safetyhook::create_mid(pattern.get_first(16), [](SafetyHookContext& regs)
    {
        const auto fMotionBlend = *reinterpret_cast<const float*>(regs.eax + ZoneGlowMotionBlend);
        const auto fIntensity = regs.xmm0.f32[0];
        regs.xmm0.f32[0] = 2.0f * fIntensity * (1.0f - fMotionBlend) / (1.0f - fIntensity * fMotionBlend);
    });

    pattern = hook::module_pattern(GetModuleHandle(L"D3DDrv"), "39 28 74 1C 8B 8E 04 03 00 00 8B 81 ? ? 00 00 8B 10 68");
    static auto TechniqueHook = safetyhook::create_mid(pattern.get_first(0x34), [](SafetyHookContext& regs)
    {
        *reinterpret_cast<const char**>(regs.esp + 4) = GetTechnique(pRenderedZone);
    });
}
