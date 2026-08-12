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
 * Magmadar (Molten Core)
 *
 * Spell ids mirror boss_magmadar.cpp.
 *
 * Reactions:
 *  - Lava Bomb drops a Conflagration patch on the floor. Move off it.
 *  - Frenzy has to be removed by a hunter's Tranquilizing Shot, otherwise the tank dies. This is the
 *    one mechanic on this boss that a raid loses to if nobody reacts.
 *  - Lava Breath is a frontal breath, so nothing but the tank belongs in front of him. The generic
 *    positioning already moves melee behind the target; this keeps ranged out of the cone too.
 */

enum
{
    NPC_MAGMADAR                = 11982,

    SPELL_FRENZY                = 19451,
    SPELL_MAGMASPIT             = 19449,
    SPELL_PANIC                 = 19408,
    SPELL_LAVABOMB              = 19411,
    SPELL_LAVABOMB_MANA         = 20474,
    SPELL_CONFLAGRATION         = 19428,

    SPELL_TRANQUILIZING_SHOT    = 19801
};

class bot_boss_magmadar : public PlayerbotBossAI
{
    public:
        uint32 GetBossEntry() const override { return NPC_MAGMADAR; }
        char const* GetBossName() const override { return "Magmadar"; }

        bool OnCombatTick(PlayerbotBossContext& ctx) override
        {
            // Get off the burning patch first, it ticks for a lot
            if (ctx.MoveOutOfGroundEffect(SPELL_CONFLAGRATION))
            {
                ctx.Announce("Standing in Conflagration, moving!");
                return true;
            }

            // Frenzy: a hunter has to tranquilize it
            if (ctx.BossHasAura(SPELL_FRENZY) && ctx.bot.getClass() == CLASS_HUNTER)
            {
                if (ctx.bot.HasSpell(SPELL_TRANQUILIZING_SHOT) && ctx.bot.IsSpellReady(SPELL_TRANQUILIZING_SHOT)
                        && ctx.ai.CastSpell(SPELL_TRANQUILIZING_SHOT, *ctx.boss) == SPELL_CAST_OK)
                {
                    ctx.Announce("Tranquilizing Magmadar!");
                    return true;
                }
            }

            return false;
        }
};

REGISTER_PLAYERBOT_BOSS_AI(bot_boss_magmadar);
