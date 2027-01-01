#pragma once
#include "Shared/Console/StoriesBindings.hpp"

namespace console::gta
{
    // Presentation order only. The game adapters keep their own storage order.
    struct BindingGroup
    {
        unsigned count;
        stories::Action actions[7];
    };

    namespace bindingMenu
    {
        using namespace stories;
        inline constexpr BindingGroup groups[] = {
            { 6, { Forward, Backward, Left, Right, Sprint, Walk } },
            { 5, { Jump, Crouch, Attack, NextWeapon, PrevWeapon } },
            { 6, { Accelerate, Brake, SteerLeft, SteerRight, Handbrake, Horn } },
            { 5, { VehicleFire, LeanForward, LeanBack, NextRadio, PrevRadio } },
            { 4, { TurretLeft, TurretRight, TurretUp, TurretDown } },
            { 5, { Aim, NextTarget, PrevTarget, ZoomIn, ZoomOut } },
            { 2, { LookLeft, LookRight } },
            { 6, { EnterVehicle, Camera, LookBehind, Phone, Mission, Pause } }
        };

        constexpr bool Complete()
        {
            bool seen[ActionCount]{};
            for (const auto& group : groups)
                for (unsigned i = 0; i < group.count; ++i)
                {
                    if (seen[group.actions[i]])
                        return false;
                    seen[group.actions[i]] = true;
                }
            for (bool present : seen)
                if (!present)
                    return false;
            return true;
        }
        static_assert(Complete());

        inline constexpr const char* names[][8] = {
            { "On foot", "Actions", "In vehicles", "Vehicle controls", "Turret", "Camera and aiming", "Look around", "General" },
            { "A pied", "Actions", "En vehicule", "Commandes vehicule", "Tourelle", "Camera et visee", "Regarder autour", "General" },
            { "Zu Fuss", "Aktionen", "Im Fahrzeug", "Fahrzeugsteuerung", "Geschuetz", "Kamera und Zielen", "Umsehen", "Allgemein" },
            { "A piedi", "Azioni", "Nei veicoli", "Comandi veicolo", "Torretta", "Telecamera e mira", "Guardati intorno", "Generale" },
            { "A pie", "Acciones", "En vehiculos", "Controles vehiculo", "Torreta", "Camara y punteria", "Mirar alrededor", "General" }
        };
    }
}
