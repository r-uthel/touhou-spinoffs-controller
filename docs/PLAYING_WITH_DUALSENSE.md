# Playing TH075 with a DualSense

A practical guide to the controls and basic fighting mechanics in **Touhou 7.5: Immaterial and Missing Power**. This assumes the working controller setup and the button layout below.

## Your DualSense layout

| In-game control | DualSense | What it does in a fight |
|---|---|---|
| **A** | **Circle (O)** | Quick/light attack. Close up it is a physical attack; at longer range it becomes a projectile. |
| **B** | **Cross (X)** | Stronger/heavier attack. It also changes into a projectile at longer range. |
| **C** | **Square (□)** | Shoots projectiles. This is your main dedicated shot button. |
| **D** | **Triangle (△)** | Dash and special movement actions. It is also used for the spell-card commands described below. |
| **Pause** | Bind separately | Opens the pause menu. You can assign Options to this field if you want. |

Movement is on the left stick. The labels A, B, C, and D refer to the game's control names, not the letters printed on a keyboard.

## Moving and defending

Directions are relative to your character and the opponent:

- **Toward** the opponent moves you closer.
- **Away** from the opponent makes you retreat. Holding away also blocks incoming attacks.
- **Down** crouches.
- **Down + away** crouches and blocks low.
- **Up** jumps. Up+toward jumps forward; up+away jumps backward.

You do not need a separate block button. Hold away to stand-block, or down+away to crouch-block. Some attacks must be blocked standing and others crouching. Blocking at the wrong height drains your spirit gauge; when that gauge is empty, certain guard-breaking attacks become much more dangerous.

The game changes which direction counts as toward or away when the fighters cross over. Think in relation to the opponent, not the left and right edges of the screen.

## What the four buttons actually do

**A — Circle: light attack**

Use this for quick close-range attacks and to start learning your character's basic strings. At close range it is a physical strike; when the opponent is far away, the same button produces that character's A projectile instead. Holding a direction changes which version comes out.

**B — Cross: heavy attack**

This is the heavier physical attack, with different timing and properties from A. It also becomes a projectile at range. It is not simply a stronger copy of A: directional, crouching, jumping, and character-specific versions can behave quite differently.

**C — Square: projectile**

C fires a projectile rather than turning into a close-range punch or kick. It is useful for making the opponent approach, interrupting movement, or controlling space. Shooting consumes the spirit gauge, so do not fire endlessly when the gauge is low. Some characters also have directional or aerial versions of C.

**D — Triangle: dash and movement**

D is the game's movement/action button. Its most useful actions are:

- Hold **toward + D** to run forward.
- Press **away + D** to back-dash.
- In the air, use **toward + D** or **away + D** to air-dash.
- Use D as you initiate a jump for a high-jump.

You can also perform the basic run, back-dash, and air-dash by quickly tapping the relevant direction twice, without D. While running, A or B gives you a dash attack; these are different from the ordinary standing attacks.

Dashes and high-jumps are especially important because they **graze** many projectiles: while performing these actions, many enemy shots pass through you without hitting. Grazing is not general invulnerability, though. It will not save you from an ordinary melee attack, and not every projectile behaves identically.

## Direction changes your attacks

A, B, and sometimes C do not have just one attack each. The game checks what your character is doing when you press the button:

- **Standing + A/B:** your ordinary standing attack.
- **Toward + A/B:** a forward-leaning or advancing attack.
- **Down + A/B:** a crouching attack, often with a different reach or angle.
- **Jump + A/B/C:** an aerial version of that attack.
- **Running + A/B:** a dash attack.

The exact animation and purpose depend on the character. One character's forward-A might be a quick advancing strike, while another character's version might reach upward or serve a different combo purpose. The same is true of crouching and aerial attacks. There is no universal promise that every directional version is a low, launcher, or anti-air.

To see your character's actual attacks, open the command list from the character-select or pause/menu screen. It shows the moves for the character you chose. Try each entry in Practice mode so you can see its range and timing without a match getting in the way.

## Reading move commands

The Japanese move lists use a number pad layout for directions:

```text
7 8 9     up-back   up   up-forward
4 5 6     back      —    toward
1 2 3     down-back down down-forward
```

The numbers are relative to the way your character is facing. If you are facing left, the physical left/right directions are reversed.

Examples:

- **5A** means press A with no direction held (standing A).
- **6B** means toward + B.
- **2A** means down + A (crouching A).
- **jC** means jump, then C (an aerial projectile).
- **66** means tap toward twice; this starts a dash/run.
- **22D** means down, down, then D.
- **236D** means down, down-forward, toward, then D.

For a command, make the directions in order and finish with the button. Do not press every direction simultaneously. The input needs to be quick and continuous, but it is a short sequence rather than one giant stick direction.

## Spell cards and the defensive bomb

These are two different systems, and both use buttons you already mapped.

### Spell cards — Triangle (D)

You choose spell cards before the match. During a round, build at least one spell-power stock (shown by the counter near the bottom of the screen), then:

1. **Declare:** down, down, then **D (Triangle)** — written **22D**.
2. **Cast:** down, down-forward, toward, then **D (Triangle)** — written **236D**.

Declaring is not the attack itself. It activates your spell-card state, gives you a limited window to use the card, and restores the recoverable red portion of your health. Once declared, use 236D to cast the card. The spell is powerful, so look for a good opening rather than throwing it out while the opponent is ready to block.

### Reijeki / defensive bomb — Square (C)

Press **down, down, then C (Square)** — written **22C** — to use a Reijeki if you have a bomb stock available. It is primarily a defensive escape/push-away tool that can interrupt pressure and create space. Its version changes depending on whether you use it freely, during an attack, or while guarding, so it is worth testing in Practice mode. Watch the bomb stars near the spirit gauge so you know how many uses remain.

## Two gauges to watch

- **Spirit gauge:** used by shots and affected by blocking projectiles, air-blocking, and blocking attacks at the wrong height. If it empties, you enter a spirit-crash state and lose access to some options until it recovers.
- **Spell power:** the number used to declare a spell card. It builds as the fight progresses, including through attacking, taking or guarding attacks, and grazing shots.

## A simple way to learn

Start in Practice mode with one character:

1. Try standing A, B, and C at close range, then repeat from farther away. Notice how A and B change when the opponent is distant.
2. Try toward+A, down+A, jump+A, then repeat with B. You are learning that the direction changes the move, not just your position.
3. Practice holding away to block, then down+away to block low.
4. Practice forward dashes and air dashes through projectiles. Then try a dash attack with A or B.
5. Open the command list and learn one special move, one 22C Reijeki, and your 22D / 236D spell sequence.

You do not need to memorize every move at once. Learn your character's basic A/B/C attacks first, then add movement, defense, and one or two special commands.

## References

- [Touhou 7.5 strategy wiki — game system, guard, spirit gauge, spell cards, and Reijeki](https://wikiwiki.jp/th075/ゲームシステム)
- [Touhou 7.5 strategy wiki — direction notation and command notation](https://wikiwiki.jp/th075/)
- [Touhou 7.5 official demo manual transcription](https://thwiki.cc/index.php?setlang=en&title=附带文档:东方萃梦想WEB体验版/Manual)
- [Community explanation of the controls and movement](https://moriyashrine.org/threads/i-am-confoos.570/)
