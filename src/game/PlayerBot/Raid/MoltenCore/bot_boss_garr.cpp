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
 * Garr (Molten Core)
 *
 * Spell ids mirror boss_garr.cpp.
 *
 * Reactions:
 *  - A Firesworn add detonates when it dies (Eruption) and hits everything around it hard. Melee that
 *    brought one low needs to step out before it goes off.
 *  - Antimagic Pulse strips magic buffs off the raid, nothing to react to.
 */

enum
{
    NPC_GARR                    = 12057,
    NPC_FIRESWORN               = 12099,

    SPELL_ANTIMAGICPULSE        = 19492,
    SPELL_MAGMASHACKLES         = 19496,
    SPELL_ERUPTION              = 19497,
    SPELL_MASSIVE_ERUPTION      = 20483,

    // Health below which a Firesworn is about to detonate
    ERUPTION_HEALTH_PERCENT     = 20,
    // Eruption reaches about 10 yards
    ERUPTION_SAFE_DISTANCE      = 14
};

class bot_boss_garr : public PlayerbotBossAI
{
    public:
        uint32 GetBossEntry() const override { return NPC_GARR; }
        char const* GetBossName() const override { return "Garr"; }

        bool OnCombatTick(PlayerbotBossContext& ctx) override
        {
            // A Firesworn that is nearly dead is a bomb. Melee has to leave before it detonates.
            Creature* firesworn = ctx.FindCreature(NPC_FIRESWORN, float(ERUPTION_SAFE_DISTANCE));
            if (firesworn && firesworn->GetMaxHealth())
            {
                const uint32 healthPercent = uint32(firesworn->GetHealth() * 100 / firesworn->GetMaxHealth());
                if (healthPercent <= ERUPTION_HEALTH_PERCENT)
                {
                    if (ctx.RunFromCreature(firesworn, float(ERUPTION_SAFE_DISTANCE)))
                    {
                        ctx.Announce("Firesworn about to erupt, stepping back!");
                        return true;
                    }
                }
            }

            return false;
        }
};

REGISTER_PLAYERBOT_BOSS_AI(bot_boss_garr);
