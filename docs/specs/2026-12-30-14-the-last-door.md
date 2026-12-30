# The last door

Milestone 5 takes the [walk into Low Ferry](2026-12-27-low-ferry-demo.md) from the dry lakebed to the saloon and back. The playtest question is simple. Once you have seen the street in daylight, can you find your way home in the dark and tell what the town lost or gained?

## The first walk

Start with `Scripts/play.sh -Seed=2`. Leave the landing shortcut off. Look for the ferry stacks between the rooflines.

1. The skiff lies below the side window of the green house. Its line still goes to a post with a water gauge. Round the corner and use **E** at the porch window. Count the plates and look for the chair pulled away from the table.
2. Across the road the ticket grille faces the lake. The door faces town. Its chain and padlock should be visible at arm’s length. Read the painted population board before going any farther.
3. Walk into the wheelwright opposite the well. Try both cameras with **V**. Come back through the same opening. The wheels and bench should leave room for a turn. Continue past the Pike house and the telegraph office.
4. The feed store and dry goods shop face one another on the last stretch to the gangway. Find the scales, the empty trough and the striped awning. You can enter all three shops. They are scenery with no new vendors, objectives or supplies.
5. On the deck, turn around. You should see the road through the two hanging signs. Leave the fight and the call to the player. Ask where they expect the last door to be.

## Through the closet

For a shorter art check run `Scripts/play.sh -LFCast -LFOffice -Seed=2`. This starts at night facing the telegraph office. Everyone survived, the call is over and the closet is open. Walk around the left end of the counter. Use **E** at the supplies closet and leave the white room through the wooden door under EXIT.

In an ordinary night the phone waits across from the four washers. The plates show a washer number and cycle status. A drum keeps turning even when empty. Only returning its owner stops it. A forgotten man leaves his own object behind the glass. Inspect one with **E**, take the call, then look again.

| Drum, left to right | Object when forgotten | Rehearsal |
| --- | --- | --- |
| Teague | Folded red coat | `night-kill` |
| Odell | Patched cap | `pike` |
| Wick | Belt | `wire` |
| Jubal | Pail with a copper patch | `well` |

On the way out, compare the same three things you saw on arrival. The numbers change on the original painted board. The booth loses its chain and the same door opens onto light. The head count alone cannot tell you who is home. At the supper window, the table and the lamp stay put. Only the other line puts a figure between the player and the table. That figure has no name or dialogue.

## What drives the scenery

- `FLFNightRecord` owns the count, the doors and the outcome of the call. `FLFStreetSet` selects the matching painted number, lock, light and figure. It holds no second copy of the night. `ALFTown` owns the interaction points, collision, door pivot and four drum axles.
- The buildings and shop displays are authored in centimetres in the [Blender kit](../../SourceArt/Ferry/README.md). The dressed town uses hidden collision geometry, with separate stops for large furnishings. The deck and its shot surfaces keep their existing layout.
- The laundromat occupies a separate part of the world. The old hills cross its floor. During the door fade the game hides the basin and sky. Leaving restores both with the current night lighting. The room, controls, labels, shells and contents stop drawing at a distance.
- The original environment is available with `-LFBlockout`. A missing street mesh falls back to the prototype street. The new street uses the updated `SM_Shore` from the same build. Mixing that mesh with the previous street leaves duplicate trim or missing roofs.

## Verify

Run one Unreal process at a time. These checks work with the written Operator.

```bash
Scripts/build.sh
Scripts/test.sh
LF_OPERATOR=none Scripts/autoplay.sh street -Seed=2
LF_OPERATOR=none Scripts/autoplay.sh street -LFCast -LFOffice -Seed=2
LF_OPERATOR=none Scripts/autoplay.sh street -LFLastWash -Seed=2
LF_OPERATOR=none Scripts/autoplay.sh night-kill -Seed=2
LF_OPERATOR=none Scripts/autoplay.sh pike -Seed=2
LF_OPERATOR=none Scripts/autoplay.sh wire -Seed=2
LF_OPERATOR=none Scripts/autoplay.sh well -Seed=2
```

Read the verdicts and inspect `Saved/AutoPlay/<script>/result.json`. The `street` route places Haldane in front of each shop, walks him through the doorway and out again with movement input, then plays the full `night-talk` route. It checks the population, booth and window against the record and verifies the basin is present outside and hidden inside. With `-LFCast -LFOffice` the shorter run starts after the call, checks the door both ways and walks the laundry floor from the first drum to the last, then back to the phone. The four full-night `*_shapes` notes count visible Unreal basic meshes on the town actor. Expect zero in the dressed version and positive counts with `-LFBlockout`. Save the first captures before comparing because a repeat run replaces the same directory.

The optional `-LFLastWash` art check stages five outcomes in sequence using the night rules. It photographs the population board from nine down to five, checks that the town never names a forgotten man, then visits the four loaded machines together. The ordinary `street` playthrough reaches ten.

For a human check, use the arrival and return shots, then walk close to the buildings in both camera modes. Watch the porch posts, awnings, shop entrances and door edges. The shape count cannot detect a bad seam or a camera clipping through a shelf.
