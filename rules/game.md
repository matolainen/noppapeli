# Game rules

These are the rules of the game. Host settings, scoring, set-aside dice, keep, bust, turn order, and winning are all defined here.

## Host settings

The host chooses three settings when the game is created:

- **Player count.** How many players sit at the table.
- **Round count.** How many turns each player takes.
- **Dice count, N.** A whole number from 5 to 10.

N stays the same for every roll in that game, including a fresh roll after every die has scored.

## Dice and a turn

Dice are six-sided. A turn starts by rolling all N dice. The points from the rolls in one turn form that turn’s **running total**, which starts at zero.

## Scoring one roll

Dice from one roll are grouped by face. Each group is scored once. Several groups on the same roll all count, and the roll’s score is the sum of those groups. A later roll is scored on its own. It is never combined with dice that were set aside earlier.

For a group of n matching dice:

- **1s.** One die scores 100 and two score 200. For n from 3 to 10, the group scores (n − 2) × 1000. Six 1s score 4000. Ten 1s score 8000.
- **5s.** One die scores 50 and two score 100. For n from 3 to 10, the group scores 5 × (n − 2) × 100. Six 5s score 2000. Ten 5s score 4000.
- **2, 3, 4, and 6.** One or two dice score 0. For n from 3 to 10, the group scores pips × (n − 2) × 100. Six 6s score 2400. Ten 6s score 4800.

The full table, for n from 1 to 10:

| n | 1s | 2s | 3s | 4s | 5s | 6s |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 100 | 0 | 0 | 0 | 50 | 0 |
| 2 | 200 | 0 | 0 | 0 | 100 | 0 |
| 3 | 1000 | 200 | 300 | 400 | 500 | 600 |
| 4 | 2000 | 400 | 600 | 800 | 1000 | 1200 |
| 5 | 3000 | 600 | 900 | 1200 | 1500 | 1800 |
| 6 | 4000 | 800 | 1200 | 1600 | 2000 | 2400 |
| 7 | 5000 | 1000 | 1500 | 2000 | 2500 | 3000 |
| 8 | 6000 | 1200 | 1800 | 2400 | 3000 | 3600 |
| 9 | 7000 | 1400 | 2100 | 2800 | 3500 | 4200 |
| 10 | 8000 | 1600 | 2400 | 3200 | 4000 | 4800 |

## Set aside

A group worth points is set aside. Dice in a group worth zero stay available. The only dice that can be rolled again are the ones that did not score on the latest roll.

Points from a follow-up roll are added to the running total. Set-aside dice do not merge with the new roll. Two saved 1s plus a new 1 score 200 + 100, not three 1s for 1000.

## Keep or throw again

After any roll that scores, the player may **keep** or **throw again**. Any scoring roll may be kept. There is no minimum running total.

**Keep** adds the running total to that player’s score and ends the turn.

**Throw again** rolls only the dice that did not score. If every die on the roll scored, there is nothing left to throw, so the player may instead roll a fresh N. Points from that fresh roll are added to the running total too. The new roll is then scored, set aside, and resolved on its own, like any other roll.

## Bust

A roll worth zero ends the turn at once. The player does not keep or throw again. The whole running total is subtracted from that player’s score, and the score cannot go below zero. A zero on the opening roll subtracts nothing, because the running total is still zero.

## Turn order and winning

Players take turns in the order they joined. Each player takes one turn, then the next player in that order takes one, and so on. Every player plays the same number of turns, equal to the round count.

When each player has played every round, the highest score wins. A tie for the highest score is a shared win.

## Worked examples

**Several groups on one roll.** In a 5-dice game, `1, 1, 1, 5, 2` scores 1050: three 1s are 1000, the 5 is 50, and the 2 is 0. The three 1s and the 5 are set aside. Only the 2 can be rolled again.

**Follow-up that scores.** Rolling that leftover die and getting a 1 scores 100 on its own. The running total becomes 1150. That new 1 does not join the three 1s already set aside.

**Follow-up that busts.** Rolling that leftover die and getting a 3 scores 0. The turn ends, and 1050 is subtracted from that player’s score. If the score was 400, it becomes 0. If the score was 2000, it becomes 950.

**Saved dice stay separate.** Two 1s set aside earlier are worth 200. A later roll of a single 1 adds 100. The turn’s points from those dice are 300, not 1000.

**Every die scored.** In a 6-dice game, six 1s on the opening roll score 4000. Every die scored, so the player may keep 4000 or roll six new dice. A later scoring roll is added to the 4000. A later roll of zero subtracts the whole running total, down to a floor of zero.
