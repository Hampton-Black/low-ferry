# Five Rounds at Low Ferry: Unreal demo design

2026-12-27 · source: the Duet doc "Five Rounds at Low Ferry: a small gunslinger demo" (2026-12-24)

## Intent

Find out whether this idea is fun before investing in it. The deliverable is one playable loop of about 15 minutes in Unreal 5.9, in grey boxes, that a person who has not been told the rule can sit down and finish.

The fight decides everything. The town, the forgetting, the door and the call exist so that firing a round has a cost the player can see. If planning a shot does not feel good, and holding fire is not tense, nothing else here matters.

## Scope, as agreed

The whole loop, with a live AI Operator.

- Approved by Hampton on 2026-12-27: whole loop, live AI Operator, Venice AI as the provider (not the Claude API), free ready-made assets allowed where they speed things up.
- Stated to Hampton and not objected to: the doc's invented cast is used as written, the story stays as dark as written, both cameras are on a key, the repo is private.
- Approved by Hampton on 2026-12-27, after reading this document: the game design below, plus one addition of his: the night ends at a last door that starts it again, so different approaches can be tried back to back.

Everything below that is not in the Duet doc is the builder's call, marked **(call)**.

## Goals

1. The loop plays start to end: arrive, take the job, ask around, fight, see what changed, open the door, take the call, walk home.
2. The fight is five big decisions. Each shot is planned while time crawls, then happens in a second.
3. The forgetting is never wrong. Rules decide it, and tests cover the rules.
4. The Operator is worth talking to, never contradicts what the player did, and cannot be talked into giving anyone back.
5. First and third person are both playable, switched on a key, so the camera question can be settled by playing.
6. A clean clone builds and runs on this Mac from one command.
7. The night can be played again without quitting. The last door starts it over, and each night is logged on its own, so two approaches can be compared in one sitting.

## Non-goals

From the doc's "Leave out": open world, horse, companions, inventory, levels, saving, extra guns, a second town, talking faces, AI-written quests.

Also out for this build **(call)**: the Operator's spoken voice (she is text on screen for now), final art and sound, gamepad, Windows, a packaged app.

## Anti-goals

Any of these makes the demo a failure even if it runs:

- A fight you can win by aiming fast.
- An Operator who gets a fact about the night wrong, or who returns someone without the cartridge.
- Anyone in town remarking on the strange rule or the strange place.
- Any name, character, place or plot point taken from the Dark Tower books. They inspire the mood only.

## The cast

All names are placeholders, as in the doc. The three hired men, their secrets and the townspeople who hold them are new **(call)**; the doc only says each of the four men has one secret you can learn in town.

| Who | Where you meet them | What they are for |
| - | - | - |
| Haldane | (you) | A hired gun. Six chambers: five live rounds, one empty with no casing. |
| Captain Bray | The ferryboat saloon | Gives the job. Teague's sister. Keeps the logbook and the family photograph. |
| Nat | At the Captain's bar | Teague's young son. Tells you his father's secret. |
| Hester Pike | Homes, first house | Odell's mother. Keeps a photograph of the two of them and a lamp in the window. |
| Ines Calder | Telegraph office | The clerk. Knows what Wick wired home. The closet is behind her counter. |
| Tobiah | The town well | Old well-keeper. Knows who carries water at night. |
| Teague | Arrives at dark | Seized the well. Bray's brother, Nat's father. |
| Odell Pike | Arrives at dark | Hired man. Local. |
| Wick Marrow | Arrives at dark | Hired man. Local. |
| Jubal Reese | Arrives at dark | Hired man. Local. |

The three hired men are local men **(call)**. Teague hired who was there, which is why the town knows them and why the sign counts them.

### The four secrets

| Man | Learned from | The secret | What Haldane calls out |
| - | - | - | - |
| Teague | Nat | He took the well to pay for Nat's way out of town. | "Nat told me what the well is for." |
| Odell Pike | Hester Pike | His mother thinks he lays rail. He sends his pay home to her. | "Your mother thinks you lay rail, Odell." |
| Wick Marrow | Ines Calder | The gun was his brother's. He has never fired it. | "That's your brother's gun, Wick. You've never fired it." |
| Jubal Reese | Tobiah | He carries water to the houses at night, after Teague's men are asleep. | "I know who carries the water at night, Jubal." |

Each secret makes its man human, and each does two things in the fight: it lets a bullet bend to him, and it lets you talk him down. The doc's catch holds: the people you know best are the easiest to kill.

## The loop, beat by beat

1. **Arrive.** Dusk, on the dry lakebed south of town. A line on screen: five rounds, one chamber empty, and you can't remember who it was for. Walking north you pass the house with supper laid. Nobody is home.
2. **Take the job.** Bray, in the saloon aboard the ferryboat. She wants Teague stopped. He comes at dark with three men.
3. **Ask around.** Optional, and the player decides when it ends. Nat, Hester, Ines and Tobiah each give one secret. The photograph, the logbook and the sign can be read now, so the player has a "before" to compare.
4. **Fight.** Tell Bray you're ready **(call)**. The light drops to night and the four men come up the gangway. Four men, five rounds.
5. **See what changed.** The town has corrected itself. Nobody mentions it.
6. **Open the door.** The closet in the telegraph office opens on the laundromat.
7. **Take the call.** The payphone rings. Talk to the Operator. Trade one cartridge for one name, or don't.
8. **Walk home.** Back through the door. The town shows the choice. At the landing, where the street meets the lakebed, a plain card lists what you fired and who the town remembers.
9. **Go through the last door.** The ticket hut at the landing was chained when you arrived. Now it stands ajar. Step through and you are crossing the dry lakebed at dusk, with five rounds and one chamber empty.

## The town

Laid out as in the doc's map, north at the top:

```
        [ Ferryboat: saloon + deck ]      [ Laundromat ]  (not in town;
                    |                           ^           reached by the door)
                    |  street                   | the door
   [ Homes ]--------|--------[ Telegraph office: counter, closet ]
                    |   (o) Town well
   [ Empty house ]--|--------[ Population sign ]
     supper laid    |
                    v
              Dry lakebed (start)
```

One short street, small enough to see end to end. Buildings are grey boxes with door gaps and no roofs you can't see past **(call)**. Text in the world (the sign, labels on the photograph and logbook) is plain rendered text.

## The gunfight

### What the player does

1. **Go still.** Hold the still key while standing. The world drops to a crawl for one held breath. You see what each man is about to do as a short word over his head: *drawing*, *eyeing the rail*, *waiting*, *rattled*. Moving, or running out of breath, ends it.
2. **Draw the line.** While still, the bullet's path is drawn from the muzzle through your aim. Where it meets metal it bounces, up to twice. Metal on the deck: the ship's bell, the winch, the anchor chain.
3. **Bend it, if you know him.** Aim at a man whose secret you have, hold the bend key, and the line curves around his cover to reach him. It does nothing for a stranger.
4. **Let go.** Fire. Everything snaps back to full speed and the round flies the line you drew. Releasing the still key without firing also snaps back, and costs nothing.

You can only fire while still **(call)**. That is what makes each shot a plan, and it keeps quick aim out of the fight.

While still, you can also **call out** a secret at the man you're aiming at. A rattled man whose secret you call backs down: he drops his gun and walks off the deck.

### What a round can do

| Use a round to | What happens | What it costs |
| - | - | - |
| Kill | The line ends in a man. He drops. | The town forgets him. |
| Warn | The line passes through the lamp or trips the winch. The men lose their nerve (*rattled*). | One round. Nobody is forgotten. |
| Disarm | The line ends in a gun hand while he is drawing. He is rattled and has no gun, and leaves the deck. | One round. Nobody is forgotten. |
| Save it | Nothing now. | You fight with less, but a live round buys back a name. |

- **The lamp** is glass: the round passes through, the lamp goes out, the deck goes dark, every man is rattled, and the men shoot worse for the rest of the fight.
- **The winch** is metal: the round bounces, and the first hit trips it. The anchor chain runs out with a roar and every man is rattled **(call)**.
- **The bell and the anchor chain** are metal and only bounce.

So one round can bounce off the bell, pass through the lamp and take the gun from a man's hand, as in the doc's example.

### The men

Ordinary game AI, written as a small state machine in code.

- Each man holds a piece of cover on the deck and cycles: **hide**, **telegraph** (a second or so, visible as *drawing* or *eyeing the rail*), then **act** (lean out and shoot, or run to other cover).
- A hiding man can only be reached by a bounce or a bend. A man who is telegraphing or shooting is open to a straight line.
- **Rattled** lasts a few seconds. A rattled man doesn't shoot. If you call his secret in that time, he backs down. If not, he steadies and carries on.
- The fight ends when every man is dead, backed down or disarmed.

### The player

- Two hits are survivable. The third restarts the fight from its first moment, with the rounds and secrets you walked in with.
- Deck cover stops their shots as it stops yours.
- No ammunition anywhere in town.

### Numbers to start from

All in one tuning file, all guesses:

| Thing | Start at |
| - | - |
| World speed while still | 5% |
| One held breath | 6 seconds |
| Breath recovery | 2.5 seconds |
| Rattled lasts | 10 seconds |
| Man hides for | 2.5 to 4.5 seconds |
| Telegraph lasts | 1.2 seconds |
| Chance a man's shot hits you in the open | 50%, halved in the dark, zero behind cover |
| Bounces per round | 2 |

## The forgetting

One rule: **whoever you killed was never here.** The game keeps a single record of the night (who is dead, who backed down, what each round did, which secrets you learned, who was returned). Everything in town reads from that record, so nothing can disagree with it.

### What the town corrects

| If he dies | The sign | A thing | A person |
| - | - | - | - |
| Teague | drops by one | Bray's family photograph shows two people, close together, where there were three. A line in her logbook is blank. | Bray never had a brother. Nat is waiting at the bar to be collected and can't say by whom. |
| Odell Pike | drops by one | Hester's photograph shows her alone. | The lamp is still lit in her window. She can't say why she lights it. |
| Wick Marrow | drops by one | The wire pinned on Ines's board is a blank form. | Ines has no record of the name. |
| Jubal Reese | drops by one | The buckets by the well are dry. | Tobiah says nobody has carried water since the chain went on. |

The sign starts at **POP. 9** **(call)**: Bray, Teague, Nat, Hester, Odell, Ines, Wick, Tobiah, Jubal.

A man who backed down is alive and remembered. He is in town afterwards with a line of his own.

### The casings

A revolver keeps its spent casings. The gun on screen shows six chambers: live, spent, or empty. A spent casing that killed a man carries his name, and only you can read it. The sixth chamber is empty with no casing, which is why its name is gone even for you.

## The door and the laundromat

After the fight, the closet behind the telegraph counter leads to an empty laundromat, late at night, from about our own time. It is a separate room, lit flat and white, nothing like the town.

- The machines are turning. For each man you killed, one machine holds something of his: Teague's coat, Odell's cap, Wick's gun belt, Jubal's bucket **(call for the last three)**.
- A payphone rings until you pick it up.
- Nobody in town has anything to say about the closet.

## The Operator

The only AI character, and the only place free text is typed. She is calm, short-spoken and hard to fool, as in the doc's sample call.

### Who decides what

| Thing | Decided by |
| - | - |
| What happened tonight | The night's record. She is handed it; she cannot change it. |
| Which moves she may make this turn | Rules. |
| Which move she makes, and her words | The AI, from the allowed moves and the record. |
| Whether anyone comes back, and who | The player's choice and a live round. Never her words, never the player's. |

Her four moves, from the doc: **ask**, **challenge**, **offer the trade**, **hang up**.

### How a turn works

1. The player types a line and sends it.
2. Rules work out the allowed moves for this turn. For example: no *offer* until she has asked at least once; *offer* is forced by the player's fourth line so the call stays short **(call)**; *hang up* only after the trade is made, refused or impossible.
3. The AI is sent her character, the record of the night, the conversation so far and the allowed moves. It must answer in a fixed shape: one move and one short line.
4. Rules check the answer. If the move isn't allowed, the answer is malformed, or nothing comes back in time, a written line for an allowed move is used instead.
5. When the move is *offer the trade*, the game shows the names on offer and waits: each man killed tonight, the other line (the missing sixth), or keep your rounds. Choosing a name spends one live round. With no live rounds there is nothing to choose.
6. Her last line is written, not generated **(call)**, because it states who is coming back and that must be exact. For Teague and for the other line it is the doc's wording.

If the AI can't be reached at all (no key, no network, an error), the whole call runs on written lines and the same rules. The demo is finishable either way.

### What the call has to get right

From the doc: **facts** (everything she says about the night comes from the record, so a lie gets challenged), **focus** (a stray question gets a short answer and a turn back to the dead), **power** (only the cartridge brings someone back).

## Walking home

- **A man you shot tonight comes back.** He is standing in town. He remembers the deck and your face, and says so. The sign, his thing and his person are as they were before the fight.
- **The other line.** Someone is standing in the lit window of the house with the laid table. The sign reads one higher than it ever did tonight.
- **No trade.** The town stays as you made it.

## The last door

Hampton's addition: the night loops. Which door, and what it keeps, are the builder's **(call)**.

- **Where.** A small ticket hut stands at the landing, at the south end of the street where you first walk in. Its door is chained when you arrive, and you can try it and find it shut.
- **When it opens.** After the call, or after the fight if you never go through the closet. The chain is off and the door is ajar. Dusk light shows through the gap, though it is night outside.
- **What it does.** Step through and the night begins again: the lakebed at dusk, five rounds, one chamber empty, nobody dead, no secrets learned. Like the closet, it leads somewhere it can't, and nobody in town mentions it.
- **What it keeps.** Nothing in the world. Every night starts the same, so two approaches can be compared fairly. The only trace is a count of nights: the card at the landing is headed *Night 1*, *Night 2*, and so on, and the play log keeps each night as its own entry.
- **Leaving.** There is no other ending. You stop playing by quitting from the pause menu.

The hut is one more grey box at the bottom of the map, between the population sign and the lakebed.

## How you'd know it works

From the doc, unchanged. Five players who haven't been told the rule:

- **The fight:** at least three hold fire when they had a clear shot.
- **The forgetting:** at least three notice something missing before the phone explains it.
- **The Operator:** she never contradicts what a player did, in any of the five games.
- **The choice:** at least three can say who they brought back and why.

To make that checkable, the game writes a plain log **(call)** with one entry per night: every shot and what it did, every time the player went still without firing, the full call, and the choice. Because the last door restarts the night, one sitting can produce several entries to compare.

## More fight rules, settled while writing the build section

All **(call)**.

- **Calling out is breathing out.** A call ends the stillness, like firing does. So it is one call per breath, and a rattled window is long enough for about three. Talking all four men down takes two warnings (the lamp and the winch), which leaves three rounds.
- **A call needs no clear line.** It goes to the man nearest your aim, cover or not. A voice carries.
- **The gun hand** can only be hit while a man is drawing.
- **Empty and stuck.** With no rounds, and no rattled man left to call, the fight can't be finished. After a short beat it restarts, the same as a third hit.

## How it gets built

Hampton handed over the how. Everything in this section is the builder's call, grounded in a read of the Unreal 5.9.0 install on this Mac.

### Approaches

| Approach | For | Against |
| - | - | - |
| **A. C++ only, the town spawned from code out of engine shapes, no project assets.** *Chosen.* | The repo is all text, so every change can be read and reviewed. It builds, tests and runs from the command line. The rules can be unit-tested. Nothing of Epic's is committed. | The street can't be dressed by hand in the editor until it is baked into a map. People are blocky figures. |
| B. Third Person template with the mannequin, the level authored in the editor through 5.9's agent server. | An animated hero on day one. | About 130 MB of Epic binary content. Every template class is abstract and wired through Blueprint assets that can't be diffed. Live Coding does not exist on Mac, so each C++ change is quit, build, relaunch. The agent server needs a second full editor open on an 18 GB machine. |
| C. First Person shooter variant, reskinned. | Weapons, an ammo display and opponents already exist. | Its bullets stop at the first hit, with no bounce or curve. Its ammo display is a binary widget and its opponents run on StateTree assets. The parts this demo is about would be rewritten anyway. |

Free assets were offered. For this first build they are not used: grey shapes are quicker than any import, and the doc puts look and sound last. A character and street pass is the natural next step once the loop works.

### Shape of the project

One Unreal project, `LowFerry`, with one C++ module and no `Content` assets. It starts on an engine map that holds only a player start, and builds the town when the night begins.

| Part | What it holds | Depends on the game world? |
| - | - | - |
| **Rules** | The night's record. The shot solver (straight, bounce, bend). The forgetting. The Operator's allowed moves. | No. Plain C++, unit-tested. |
| **Story** | Every written line: townspeople, the men, the Operator's fallback lines, her character sheet. | No. |
| **World** | The town builder, props, things you can read or use, the two doors. | Yes |
| **Fight** | Going still, drawing the line, firing; the four men. | Yes |
| **Operator** | The Venice client and the call. | Yes |
| **Screen** | Ammo, prompts, talk, the call, the cards. Built in code (Slate), no widget assets. | Yes |
| **Dev** | The play log. A scripted play-through that drives the game and takes screenshots. | Yes |

The rule that matters: **World, Fight, Operator and Screen read the night's record and never keep their own copy of a fact.**

### The Operator on Venice

Wired the way Emberdelve does it, scaled down to one character.

- **Key.** `VENICE_API_KEY`, read from the environment or from a git-ignored `.env` beside the project. Optional `VENICE_BASE_URL`. Never logged, never committed.
- **Model.** A config string, not a literal. It starts on the fast model Emberdelve signed off, and is changed in one ini line.
- **One call per turn.** She picks one allowed move and writes one line, returned in a fixed JSON shape. The game re-checks the move itself; the provider is not trusted to enforce it.
- **Facts in her own voice.** The record is handed to her as short sentences already phrased the way she would say them. Emberdelve's play sessions showed that facts handed over in the wrong grammatical person come back mangled.
- **Short by rule.** Length is capped in code, not requested in the prompt.
- **A deadline.** If nothing comes back in time, a written line is used. The line crackles while she "connects", so a wait reads as distance.

### Proving it works

- **Rules:** unit tests, run headless.
- **The whole loop:** scripted play-throughs that drive the real game and save screenshots at each beat. At least three: talk everyone down and take the other line; kill Teague with a bent shot and buy him back; skip the town and fight with bounces only.
- **The Operator:** the same play-throughs against a stand-in server, then a live call on Venice.
- **Not provable by me:** whether it is fun. That is what the five players are for.

### Out of scope for the builder to decide

Nothing known. If the reviewer's read of this document turns up a question only Hampton can answer, it is listed here before any gameplay is built.
