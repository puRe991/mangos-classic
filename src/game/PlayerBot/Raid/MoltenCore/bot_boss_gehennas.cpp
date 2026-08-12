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
 * Gehennas (Molten Core)
 *
 * Spell ids mirror boss_gehennas.cpp.
 *
 * Reactions:
 *  - Rain of Fire is a ground effect, so the generic handling would eventually cover it, but doing it
 *    here makes the reaction immediate instead of waiting for the aura scan to come round.
 *  - The two Flamewaker adds hit hard and must die before the boss, so damage dealers go for them
 *    while any are still up.
 */

enum
{
    NPC_GEHENNAS                = 12259,
    NPC_FLAMEWAKER              = 11661,

    SPELL_GEHENNAS_CURSE        = 19716,
    SPELL_RAIN_OF_FIRE          = 19717,
    SPELL_SHADOW_BOLT_RANDOM    = 19729,
    SPELL_SHADOW_BOLT_TARGET    = 19728
};

class bot_boss_gehennas : public PlayerbotBossAI
{
    public:
        uint32 GetBossEntry() const override { return NPC_GEHENNAS; }
        char const* GetBossName() const override { return "Gehennas"; }

        bool OnCombatTick(PlayerbotBossContext& ctx) override
        {
            // Standing in Rain of Fire is never right, not even for the tank
            if (ctx.MoveOutOfGroundEffect(SPELL_RAIN_OF_FIRE))
            {
                ctx.Announce("Rain of Fire, moving!");
                return true;
            }

            // Adds first. The tank keeps the boss where it is, healers keep healing.
            if (!ctx.IsTank() && !ctx.IsHealer())
            {
                if (ctx.SwitchTargetTo(NPC_FLAMEWAKER))
                {
                    ctx.Announce("Switching to a Flamewaker.");
                    return true;
                }
            }

            return false;
        }
};

REGISTER_PLAYERBOT_BOSS_AI(bot_boss_gehennas);
