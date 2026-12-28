# Low Ferry · The Stillness

28 December 2026 · Proposed combat pass · Start here

> Firing the perfect shot should be easy. Deciding whether to fire it should be difficult.

In the first playtest, the player learned all four secrets, tried six times to talk the men down, then finished the job by killing all four. On the walk back they wondered if the town was worse off. Keep that question. Make sure the next player knows how to spare a man before deciding to shoot him.

The [27 December demo design](2026-12-27-low-ferry-demo.md#settled-after-the-design-check) remains the authority for the playable build. These four notes collect the earlier combat sketch, character and motion tests, and the first full night in the grey box. They propose the next passes. Any change to a settled rule is a trial.

| Order | Scope | What earns the next pass |
| --- | --- | --- |
| 1 | This spec and the [combat playtest](2026-12-28-02-combat-playtest.md) | Someone can plan a bank shot, recognise a chance to speak and tell us why they chose one. |
| 2 | [Haldane and the revolver](2026-12-28-03-haldane-animation.md) | Walk, turn, draw, fire, lower and holster all work in both cameras. |
| 3 | [One finished ferry deck](2026-12-28-04-ferry-and-aftermath.md#one-minute-on-the-deck) | A minute of play conveys the gun's power and a choice without a narrator. |
| 4 | [The walk back](2026-12-28-04-ferry-and-aftermath.md#the-walk-back) | A new player notices a loss before the Operator explains the trade. |

Keep the first pass in C++ with the existing shapes and Slate. Authored characters, sound and environments come later, after a decision to introduce project assets.

## One round left

Nat has told Haldane why Teague took the well. He meant to pay for Nat's way out of town. Teague is the last man on deck. There is one cartridge left.

| Moment | What the player can do | What follows |
| --- | --- | --- |
| Teague draws behind cover. A reflection reaches his gun hand. | Take the gun out of his hand. | Teague lives. The cylinder has no live round. |
| A clear curve reaches his chest behind cover. | Hold Shift, see the bend, fire. | Nat has no father he can remember. There is nothing to trade. |
| A warning has already rattled Teague. | Lower the muzzle and say “Nat told me what the well is for.” | He walks away. One cartridge goes back to town. |

These are three possible moments across plays. The hand is only a target during the draw. Once Teague is rattled, that opportunity has passed. The early sketch used Teague for all three possibilities. The built deck gives its signature bell shot to **Odell Pike**.

## A breath, from the player's seat

1. **Plant.** Stop moving. Hold Q or right mouse. Haldane inhales. Keep the reticle steady as the shoulder comes into view. Let the player read the whole deck.
2. **Read.** Each man shows his next intention. Metal catches the light. A man drawing exposes a hand. A known man may offer a curve or be ready to listen.
3. **Plan.** Aim freely. With ammunition left, the solid thread shows the shot that would fire now. A faint curve is an invitation to hold left Shift. Release Shift to return to the ordinary line.
4. **Commit.** Left mouse or Space fires once. F calls to the named man. Moving, releasing the hold or running out of breath ends the attempt without spending a round. No steering after the shot.
5. **Resolve.** The men move at full speed again. Show the impact and any new opportunity to speak through recovery. In hold mode, staying planted with the key held starts the next breath as soon as recovery ends.

Combat stays on the deck. Keep WASD, mouse look, E to interact and V to change cameras. Space advances dialogue outside combat. Try a toggle and extended breath as separate accessibility options. In toggle mode a second press cancels and a new breath needs a fresh press. No automatic fire or speech.

## A reflection the player can choose

**Trial.** Let the player choose a piece of metal and steer the far end of the line by moving the reticle a little. Haldane finds the precise point of contact. The player still has to see the opportunity.

- Keep free aim outside a small region around visible metal. Near the chosen surface, search nearby aim points. Prefer the current valid line, then the smallest adjustment in the direction the player is moving. Keep the camera under player control.
- Offer only paths the ordinary solver can make from the current muzzle. Check what the camera can see and what the muzzle can reach. Keep both the first contact and the far end legible. A close crate can still stop the bullet.
- Let a small hand tremor leave a selected disarm alone. If the man stops drawing, clear the selection. Suppress a simultaneous fire input, spend nothing and show the lost opportunity. Require a fresh aim choice and shot before a newly lethal line can fire. Apply the same protection if the target changes.
- Preview the whole result. A warning can also end in a body. Mark the environmental hit along the path and the lethal endpoint separately.

| Contact | Existing rule to preserve |
| --- | --- |
| Bell or anchor chain | Reflect. Two reflections at most. A third metal contact stops the round. |
| Winch | Reflect. The first hit also trips the winch and rattles the men still fighting. |
| Lamp | Glass lets the round through without a bounce. Breaking it rattles the men and halves their chance to hit in the open. Both props on one shot give one warning. |
| Drawing hand | Disarm. The man drops the gun and leaves. The hand is available only during the draw. |
| Body or solid cover | Stop at the first one. A body hit kills. A man who has left the fight is ineligible. |

Start with a single reflection off the winch or chain during an early draw. Save **bell → lamp → Pike's hand** for his last cover. That is one reflection, one broken lamp and one disarm. A shot through the lamp and then off the bell is a different shot.

## One secret, two uses

Both actions address the active man nearest the reticle within the aim cone, even through cover. Show who he is. Never quietly substitute a different man whose secret happens to be known.

**Bend.** For a known target, hint at a possible curve before Shift. Holding Shift selects it. Test left, right, then over cover. A clear bend passes glass, never reflects and always ends at his chest. If all routes fail, show the obstruction and keep the round. For a stranger there is only the ordinary line. Shift alone never fires.

**Speak.** A man can hear through cover. Only a rattled man whose secret Haldane knows will stand down. When a warning lands, show him flinch and lower his gun. Keep the opportunity visible while Haldane recovers. Brighten “F · Call out Pike” when a breath starts and Pike is targeted. Fade it as he steadies. Calling to a known, steady man costs the breath. He keeps his gun. Explain that distinction before the press. Keep one call per breath for the first test.

## What the game promises

Source paths here are relative to `Source/LowFerry`. Use `Rules/LFDeckLayout.cpp` for the geometry and `Rules/LFShotSolver.cpp` for every path. The existing `FindAim` searches a grid for tests and scripted play. Borrow its search idea for a small, bounded set of nearby candidates. Reuse candidates while the scene permits, revalidate the selected plan and measure the cost. Avoid a full deck search every frame.

`FLFFightSim` commits the displayed plan once. `Fight/LFFightDirector.cpp` and `UI/SLFHud.cpp` show it. An animation, a tracer and a camera move cannot change the result. `FLFNightRecord` supplies the consequences. Show the player what the bullet will do here on the deck. Leave the rest for the walk home.
