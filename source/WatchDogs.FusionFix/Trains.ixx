module;

#include "stdafx.h"

export module Trains;

import Engine;

// The opening mission of Bad Blood runs two trains: one brings the fixers, the other is there for the player to leave on.
// When the second one gets too far away, the mission takes the player for left behind, removes all trains and sends
// another one. That also removed the first train with the player on board.
namespace TrainDistance
{
    // CLuaProximityData: two entities and what a mission does when they get closer or farther than a distance
    constexpr ptrdiff_t secondEntity = 16;

    // CTrainManager
    constexpr ptrdiff_t pTrains = 8;
    constexpr ptrdiff_t trainCount = 16;
    constexpr ptrdiff_t pPlayerTrain = 400;     // the train the player is on

    // CTrain
    constexpr ptrdiff_t pCarriages = 8;         // pointers to entity handles, a handle starts with the id of the entity
    constexpr ptrdiff_t carriageCount = 16;

    uint8_t** ppTrainManager = nullptr;

    template<typename T>
    std::span<T> Array(uint8_t* object, ptrdiff_t data, ptrdiff_t count)
    {
        return { *reinterpret_cast<T**>(object + data), *reinterpret_cast<uint32_t*>(object + count) };
    }

    uint8_t* FindTrain(uint8_t* manager, uint64_t entity)
    {
        for (auto train : Array<uint8_t*>(manager, pTrains, trainCount))
        {
            for (auto carriage : Array<uint64_t*>(train, pCarriages, carriageCount))
            {
                if (*carriage == entity)
                    return train;
            }
        }
        return nullptr;
    }

    void (*ExitRadius)(uint8_t* data) = nullptr;
    void OnExitRadius(uint8_t* data)
    {
        auto manager = *ppTrainManager;
        if (auto playerTrain = *reinterpret_cast<uint8_t**>(manager + pPlayerTrain))
        {
            auto train = FindTrain(manager, *reinterpret_cast<uint64_t*>(data + secondEntity));
            if (train && train != playerTrain)
                return;
        }
        ExitRadius(data);
    }
}

class Trains
{
public:
    Trains()
    {
        WFP::onInitEventAsync() += []()
        {
            // The game notes here that the player is on a train
            auto pattern = Engine::Pattern("48 8B 05 ? ? ? ? 48 83 B8 90 01 00 00 00 74 ? 81 8B E8 03 00 00 00 08 00 00");
            TrainDistance::ppTrainManager = reinterpret_cast<uint8_t**>(pattern.get_first<uint8_t>(7) + *pattern.get_first<int32_t>(3));

            // CLuaProximityData, the second entity left the distance
            Engine::Virtual proximity[] =
            {
                { Engine::Pattern("40 53 48 83 EC 20 B8 FF FF FF FF 48 8B D9 48 39 41 30 74 ? 48 8D 15 ? ? ? ? 48 8D 4C 24 38 E8 ? ? ? ? 48 8B 53 30").get_first(), 4, reinterpret_cast<void*>(TrainDistance::OnExitRadius), reinterpret_cast<void**>(&TrainDistance::ExitRadius) },
            };
            Engine::ReplaceVirtuals(proximity);
        };
    }
} Trains;
