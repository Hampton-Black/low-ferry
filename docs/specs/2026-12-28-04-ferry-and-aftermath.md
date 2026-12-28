# Low Ferry · The ferry at dusk and the walk home

28 December 2026 · Proposed art, sound and staging for passes three and four

A grounded Western, slowly invaded by impossible things. Start with the things someone maintains. Grease on the winch. The clean patch where a photograph sits on Bray's bar. Oil in Hester's lamp. When the fight is over, someone still tends that lamp.

Start after [the grey-box fight](2026-12-28-01-the-stillness.md) and [Haldane's performance](2026-12-28-03-haldane-animation.md) work. The [demo design](2026-12-27-low-ferry-demo.md#settled-after-the-design-check) governs the story and the night's record. The lighting, sound, camera and staging below are treatments to try.

## Three views of the same place

| State | Picture | Sound |
| --- | --- | --- |
| Arrival | Low amber sun on the dry lakebed. Bleached timber, rust, faded paint, lit windows. Enough contrast to see who lives where. | Wind, a loose fitting against wood, a bucket set down, the small sounds of a working bar. Long gaps. |
| The Stillness | Colour drains gently from the deck. Metal keeps its warmth. Dust hangs in a shaft of light. Only a bend disturbs the air around the line. | One close inhale, leather and the hammer, a restrained heartbeat. The ferry's timbers stretch into a low groan. Let a remembered phrase surface once when a bend becomes possible. |
| Return | Dusk has deepened. Keep the warm windows, familiar framing and ordinary routines. A few specific things have changed. | Restore normal distance and speed. Leave space where a familiar activity has stopped. No musical judgement on the outcome. |

Use the plain white light spilling from the telegraph closet as the first break with that palette. Inside, make the laundromat painfully ordinary. Flat fluorescent whites, sickly green edges, a scuffed plastic receiver, motor hum and one insistent ring.

## One minute on the deck

Build this length of **playable** material at near-final quality before dressing the whole street. The times describe one possible capture. Keep the player in control throughout. Use a repeatable fight state with Pike approaching his last cover, the lamp intact and the secret of at least one other man known to Haldane.

| Time | Beat | What must read from the player's view |
| --- | --- | --- |
| 0–12 s | Take in the deck. | Haldane's silhouette frames the far lanes. Bell, suspended lamp, winch and anchor chain separate against the timber. Pike starts to draw. |
| 12–17 s | Go still. | The shoulder settles. Breathing comes forward. The player nudges aim over the bell until the line goes through the glass to Pike's hand. |
| 17–21 s | Fire. | Flash, bell strike, lamp breaking, pistol leaving a hand. Pike walks away. The other men flinch. The player can see who will listen while the deck falls dark. |
| 21–26 s | Take another breath. | A curve can reach a known man's chest. His loosened grip and the call prompt offer a second way through. |
| 26–40 s | Speak, then look up. | Haldane lowers his barrel. The other gun hits the boards. Let the player see the man leave and the unchanged live-round count. |
| 40–60 s | Read the next threat. | A man who has steadied resumes the fight. Let the player choose the next angle or line up a second warning. |

For a second take, choose the curve at the same decision. Hold the framing and lighting constant. The consequence should read through the man's reaction and later through the town. The minute can end with other opponents still standing. The full demo remains four men and five live rounds.

## Camera and shot language

Default the showcase to an over-the-shoulder view. Ease closer on the draw, then give back enough width to keep the chosen surface and destination in frame. Protect the reticle from camera drift. Keep first person available throughout. Test the same line beside the player's crate, against the saloon wall and with the deck lamp out.

The prototype already colours its lines. Add shapes and motion so the meaning survives glare, a small screen, reduced colour perception and muted sound.

| Meaning | Mark | Sound and motion |
| --- | --- | --- |
| Ordinary shot | Fine solid gold thread | Still and quiet |
| Reflection | Bright amber corner with a small notch at contact | A hard spark on impact. Distinct bell, loose chain and heavy winch sounds. |
| Warning | A small mark on the intact prop, separate from the endpoint | Glass drops through the light or the winch gives way. The remaining men recoil. |
| Disarm | Pale blue broken-weapon silhouette at the hand | The pistol tumbles free. Leave room to hear it skid. |
| Lethal | Deep crimson filled endpoint with a distinct cross | Short impact. No score, reward flourish or prediction of the town's response. |
| Bend | Faint shimmering arc until selected, then one solid curve with a lethal endpoint | A fragment of the actual conversation that revealed the secret. Avoid a new line that changes its meaning. |
| Willing to listen | White pulse, named speaker and a clear F prompt when actionable | A loosened arm, dropped gaze and silence for Haldane's line. |

Keep important information available without effects or audio. Let colour and ordinary ambience return towards the end of the breath. A slight hand tremor belongs to the pose. Leave the solver steady.

Try **0.3–0.6 seconds** of visible travel on an exceptional shot. Return to full speed at commitment. Show contacts in order, with no extra delay to input or damage. Begin in the existing camera. Test an occasional cut only if the player can still track the next threat and never loses a call opportunity. [Epic's Niagara examples](https://www.fab.com/listings/0e188eca-4e54-4fb2-a9ed-d8b8a565e600) are a later reference for smoke, trails and metal impacts.

Match the dressed deck to `Rules/LFDeckLayout.cpp`. Test the bell line again after replacing a prop. A decorative rail that looks bankable but cannot reflect is misleading. Keep its finish dull or deliberately add it to the rules and test the new paths.

## The walk back

Let the player recognise a composition they saw on arrival. Show Nat waiting at the same bar, at the same height in frame. Keep the warm lamp in Hester's window even if the deck lamp broke. They are different lamps and tell different stories.

| Man | Establish before the fight | If the town has forgotten him | In the machine |
| --- | --- | --- | --- |
| Teague | Bray's family photograph, logbook and Nat at the bar | Three figures become two close together. A log entry is blank. Nat waits to be collected and cannot say by whom. | Coat |
| Odell Pike | Hester's portrait with her son and her lit window | The portrait shows Hester alone. She lights the lamp out of habit. | Cap |
| Wick Marrow | A wire pinned to Ines's board | The paper stays pinned. It is a blank form. | Gun belt |
| Jubal Reese | Buckets at the well and Tobiah's account of water carried at night | The buckets are dry. Tobiah remembers no deliveries. | Bucket |

Start with Bray, Nat and the photograph. Then build Hester's paired views and the house with supper laid. A missing chair or a newly dark window is an optional study only where it agrees with the record. Resist adding generic damage or making the whole street mourn.

### Continuity across the phone

- The well is unchained after every victory. The job was done. A disarmed man and a man who backed down both come home unarmed and remembered.
- No town dialogue, labels or signs identify a forgotten man or explain the gap. His name may survive on the case, in the laundromat, with the Operator and on the landing card. Avoid a morality meter or a warning on the fifth shot about what the phone will cost.
- One live cartridge can pay once for a name or for the other line. A returned man stands with his person, has a different line, and his machine is empty and stopped. Restore his place in the photograph, wire or buckets as appropriate. The other line puts a figure in the lit window of the house with supper laid. Its door stays shut.
- Check the population against `FLFNightRecord`. Start at nine, subtract each man still forgotten, add one for the other line. Four dead and no trade gives five. Everyone alive and the other line gives ten. Skipping the phone remains possible.
- Capture the same views before the fight, after it, after a return and on the next night. Include a night with nobody killed. The town, cylinder, machines and landing card must all agree. Run `LowFerry.Story.Forgetting` alongside the visual comparison.

The test for this pass is the walk between the ferry and the phone. Let a new player decide whether to stop at the photograph. Listen for the moment they start wondering what they have done.
