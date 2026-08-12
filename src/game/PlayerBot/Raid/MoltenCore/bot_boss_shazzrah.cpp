/*
 * This file is part of the CMaNGOS Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "../PlayerbotBossAI.h"

/*
 * Shazzrah (Molten Core)
 *
 * Spell ids mirror boss_shazzrah.cpp.
 *
 * Reactions:
 *  - Gate of Shazzrah blinks him onto a random raid member and he follows up with Arcane Explosion.
 *    Everyone who is not tanking him runs out of that explosion. This is the reaction the generic
 *    handling misses, because the danger is the boss being next to you, not a mark on the floor.
 *  - Counterspell locks the school for casters, so a caster that just ate it stops trying to cast.
 */

enum
{
    NPC_SHAZZRAH                    = 12264,

    SPELL_ARCANE_EXPLOSION          = 19712,
    SPELL_SHAZZRAH_CURSE            = 19713,
    SPELL_MAGIC_GROUNDING           = 19714,
    SPELL_COUNTERSPELL              = 19715,
    SPELL_GATE_OF_SHAZZRAH          = 23138,

    // Arcane Explosion reaches roughly 10 yards
    EXPLOSION_SAFE_DISTANCE         = 16
};

class bot_boss_shazzrah : public PlayerbotBossAI
{
    public:
        uint32 GetBossEntry() const override { return NPC_SHAZZRAH; }
        char const* GetBossName() const override { return "Shazzrah"; }

        bool OnCombatTick(PlayerbotBossContext& ctx) override
        {
            // The tank is supposed to stay on him, everyone else gets clear of the blink target
            if (ctx.IsTank())
                return false;

            // He blinked into the raid, or is simply too close for a non-tank to be safe
            if (ctx.DistanceToBoss() < float(EXPLOSION_SAFE_DISTANCE))
            {
                if (ctx.RunFromBoss(float(EXPLOSION_SAFE_DISTANCE)))
                {
                    ctx.Announce("Shazzrah is on top of us, moving out!");
                    return true;
                }
            }

            return false;
        }
};

REGISTER_PLAYERBOT_BOSS_AI(bot_boss_shazzrah);
