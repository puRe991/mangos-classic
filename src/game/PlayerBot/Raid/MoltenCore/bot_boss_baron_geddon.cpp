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
 * Baron Geddon (Molten Core)
 *
 * Spell ids mirror boss_baron_geddon.cpp so both sides stay in step.
 *
 * Reactions:
 *  - Living Bomb: the debuff sits on the bot and detonates on everyone nearby. Fleeing the spot the
 *    bot is standing on achieves nothing, it has to get away from the raid. This is exactly the case
 *    the generic ground effect handling cannot cover.
 *  - Inferno: a pulsing area effect centred on Geddon. Anyone who does not have to be in melee gets
 *    out of its range.
 *  - Armageddon: the wipe-the-raid cast at the end. Everyone runs as far as they can.
 */

enum
{
    NPC_BARON_GEDDON            = 12056,

    SPELL_INFERNO               = 19695,
    SPELL_IGNITE_MANA           = 19659,
    SPELL_LIVING_BOMB           = 20475,
    SPELL_ARMAGEDDON            = 20478,

    // Living Bomb hits everything within 10 yards, so put a safety margin on top
    LIVING_BOMB_SAFE_DISTANCE   = 15,
    // Inferno reaches about 20 yards from Geddon
    INFERNO_SAFE_DISTANCE       = 25,
    ARMAGEDDON_SAFE_DISTANCE    = 45
};

class bot_boss_baron_geddon : public PlayerbotBossAI
{
    public:
        uint32 GetBossEntry() const override { return NPC_BARON_GEDDON; }
        char const* GetBossName() const override { return "Baron Geddon"; }

        bool OnCombatTick(PlayerbotBossContext& ctx) override
        {
            // Armageddon: nothing else matters, get out of range
            if (ctx.BossHasAura(SPELL_ARMAGEDDON))
            {
                if (ctx.RunFromBoss(float(ARMAGEDDON_SAFE_DISTANCE)))
                {
                    ctx.Announce("Armageddon incoming, running!");
                    return true;
                }
            }

            // Living Bomb: run away from the raid, not away from a spot on the ground
            if (ctx.BotHasAura(SPELL_LIVING_BOMB))
            {
                if (ctx.RunFromAllies(float(LIVING_BOMB_SAFE_DISTANCE)))
                {
                    ctx.Announce("I am the bomb, moving out!");
                    return true;
                }

                // Already clear of everyone: hold position rather than run back in
                return false;
            }

            // Someone else is the bomb: keep away from them
            if (ctx.AnyGroupMemberHasAura(SPELL_LIVING_BOMB) && !ctx.BotHasAura(SPELL_LIVING_BOMB))
            {
                if (KeepAwayFromBomb(ctx))
                    return true;
            }

            // Inferno: only the tank has any business staying inside it
            if (ctx.BossHasAura(SPELL_INFERNO) && !ctx.IsTank())
            {
                if (ctx.RunFromBoss(float(INFERNO_SAFE_DISTANCE)))
                {
                    ctx.Announce("Inferno, backing off!");
                    return true;
                }
            }

            return false;
        }

    private:
        // Move away from whoever is carrying the bomb
        static bool KeepAwayFromBomb(PlayerbotBossContext& ctx)
        {
            if (!ctx.bot.GetGroup())
                return false;

            for (GroupReference* ref = ctx.bot.GetGroup()->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->getSource();
                if (!member || member == &ctx.bot || !member->IsAlive() || !member->IsInMap(&ctx.bot))
                    continue;

                if (!member->HasAura(SPELL_LIVING_BOMB))
                    continue;

                if (ctx.bot.GetDistance(member, true, DIST_CALC_COMBAT_REACH) >= float(LIVING_BOMB_SAFE_DISTANCE))
                    continue;

                // Reuse the run-from-allies logic by treating the bomb carrier as the thing to avoid
                const float angle = member->GetAngle(&ctx.bot);
                const float needed = float(LIVING_BOMB_SAFE_DISTANCE);
                float x = ctx.bot.GetPositionX() + needed * cos(angle);
                float y = ctx.bot.GetPositionY() + needed * sin(angle);
                float z = ctx.bot.GetPositionZ();

                if (!ctx.bot.GetMap()->GetHeightInRange(x, y, z))
                    return false;

                ctx.ai.InterruptCurrentCastingSpell();
                ctx.bot.GetMotionMaster()->MovePoint(0, x, y, z);
                return true;
            }

            return false;
        }
};

REGISTER_PLAYERBOT_BOSS_AI(bot_boss_baron_geddon);
