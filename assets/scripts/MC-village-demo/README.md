# Minecraft villager demo

This little demo is about defending the village from a monster mob hord. 
Your villagers start on a simple plane, you can place objects and barriers to protect them, but they can be broken.

Summon iron golems to protect the villagers and survive the wave!

## design

World:
Consists of a grid of 1x1, used for path finding.

Villagers controlled by Entity system, VillagerManager.cpp  behaviours:
    - coward, if enemy on 5m radius runs oposite direction
    - has low health
    - can heal a bit overtime
    - does not attack
    - low speed of 3m/s if attacked goes at 5m/s for a brief moment

roaming behaviour, by default, villagers roam at a certain distance from the safe point (village), once a villager detects an enemy
all of them group up on the center of the village.

Zombie:
    - medium health
    - attacks anything on a 1m radius in front
    - medium speed of 3.5m/s
    - high attack speed

Iron Golem:
    - large health
    - attacks any enemy on a 1.5m radius in front
    - slow movement of 2m/s
    - low attack speed
    - spots any enemy at 7m

Iron golems roam anywhere on the map, they don't have to stay near the villagers. 

## rules

Villagers, the first one that fits wins:
    1. enemy within 5m: run away from it, until it is 7m away. Not in a straight line: up to 45 degrees to a side,
       and a new direction every 0.5 to 1.5 seconds
    2. alarm is on: walk to the center of the village
    3. otherwise: roam

Alarm:
    - goes on when any villager runs away
    - goes off when no villager has been running for 5 seconds
    - every villager has its own spot around the center, so they don't stand inside each other

Roaming:
    - walk to a random point within 10m of the center, wait 1 to 3 seconds, pick the next one

Health:
    - villager: 20, heals 1 per second. After a hit it runs at 5m/s for 1 second
    - zombie: 40, does 4 damage per hit, 2 hits per second
    - iron golem: 200, does 20 damage per hit, 1 hit per 2 seconds. A hit counts for every enemy in a box of 2x2m in front of it

Knockback:
    - a hit throws the victim back with a small hop: about 0.8m by a zombie, 2.4m by a golem
    - golems are heavy: a zombie throws them back only half as hard, about 0.4m

Zombies:
    - always know where the nearest villager or golem is, so all of them come to the village
    - searching: nobody within 6m, walks to the nearest one at 2m/s, in a zigzag of up to 45 degrees to a side
    - chasing: somebody within 6m, goes after them at 3.5m/s
    - roaming: nobody left at all, wanders at 2m/s to random points within 10m of itself, and walks back when it is too far from the center (roamRadius)

Iron golems:
    - enemy within 1.5m: hit it
    - enemy within 7m: walk to it, however far away from the village
    - otherwise: roam, up to 18m from the center
    - left click on the ground places a new one

Barriers:
    - B turns placing on and off, left click places one, R rotates it
    - snapped to the 1x1 grid: 3 squares long and 1 thick. Not on top of another one, and not outside the map
    - nobody can walk through them
    - 100 health. A zombie walks around one when that is at most 10m longer, or else breaks it
    - a zombie that is jammed (hardly moved for 1 second) breaks one within 1.5m, also when there is a way around it
    - you get 20. A broken one doesn't come back until the reset

Permanent barriers:
    - N turns placing on and off, the rest works like a normal barrier
    - can't be broken, zombies have to walk around them
    - you get 5

Waves:
    - space starts a wave, space again stops it and resets everything: villagers, golems, barriers, and back to wave 1
    - won when all zombies are dead: the next wave has 100 more. The villagers that died stay dead
    - lost when all villagers are dead
    - golems and barriers can always be placed, and they stay when you win a wave

Path finding:
    - everybody walks around barriers, on the 1x1 grid (A*). With nothing in the way they just walk straight

## still to decide

- how many golems you can place

## build order

1. villagers roam around the center
2. zombies walk to the nearest villager
3. alarm, grouping up and running away
4. health, attacks and dying
5. golems, starting at fixed spots
6. placing golems and barriers with the mouse
7. the grid and path finding
8. waves, winning and losing
