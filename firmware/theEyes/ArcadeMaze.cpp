#include "ArcadeMaze.h"

#include <algorithm>
#include <initializer_list>

namespace ArcadeMaze {
namespace {
constexpr char layout[side][side + 1] = {
    "  #########  ",
    " #o...#...o# ",
    "#..##.#.##..#",
    "#.#.......#.#",
    "#.#.##.##.#.#",
    "#...#A.B#...#",
    "###...#...###",
    "#...#.C.#...#",
    "#.#.#...#.#.#",
    "#.#...P...#.#",
    "#..##.#.##..#",
    " #o...#...o# ",
    "  #########  ",
};
constexpr Cell noCell = UINT8_MAX;
constexpr unsigned directions = 4;
static_assert(cellCount < noCell);

constexpr bool walkable(char tile) {
    return tile != '#' && tile != ' ';
}

constexpr Cell findCell(char marker) {
    for (int cell = 0; cell < cellCount; ++cell) {
        if (layout[cell / side][cell % side] == marker) {
            return cell;
        }
    }
    return noCell;
}

constexpr Cell runnerStart = findCell('P');
constexpr Cell droneStarts[] = {findCell('A'), findCell('B'), findCell('C')};
constexpr Cell patrol[] = {side * 3 + 1, side * 3 + 11, side * 9 + 1, side * 9 + 11};
static_assert(runnerStart != noCell && droneStarts[0] != noCell &&
              droneStarts[1] != noCell && droneStarts[2] != noCell);

constexpr auto buildNeighbors() {
    constexpr int dx[] = {1, 0, -1, 0};
    constexpr int dy[] = {0, 1, 0, -1};
    std::array<std::array<Cell, directions>, cellCount> neighbors{};
    for (int cell = 0; cell < cellCount; ++cell) {
        for (unsigned dir = 0; dir < directions; ++dir) {
            const int x = cell % side + dx[dir];
            const int y = cell / side + dy[dir];
            neighbors[cell][dir] = x >= 0 && x < side && y >= 0 && y < side && walkable(layout[y][x])
                ? x + y * side : noCell;
        }
    }
    return neighbors;
}
constexpr auto neighbors = buildNeighbors();

using Distances = std::array<uint8_t, cellCount>;

Distances distancesFrom(std::initializer_list<Cell> sources) {
    Distances distance;
    distance.fill(noCell);
    std::array<Cell, cellCount> queue;
    unsigned head = 0;
    unsigned tail = 0;
    for (Cell cell : sources) {
        if (cell != noCell && distance[cell] == noCell) {
            distance[cell] = 0;
            queue[tail++] = cell;
        }
    }
    while (head < tail) {
        const Cell cell = queue[head++];
        for (Cell next : neighbors[cell]) {
            if (next != noCell && distance[next] == noCell) {
                distance[next] = distance[cell] + 1;
                queue[tail++] = next;
            }
        }
    }
    return distance;
}

bool active(const Drone &drone, uint32_t step) {
    return !drone.returning && step >= drone.releaseAt;
}

void placeActors(Round &round, uint32_t step) {
    round.runner = {runnerStart, runnerStart, Direction::Right};
    round.recent.fill(noCell);
    for (unsigned i = 0; i < droneCount; ++i) {
        round.drones[i] = {{droneStarts[i], droneStarts[i], Direction::Up}, step + 3 + i * 6, false};
    }
    round.poweredUntil = 0;
}

void refillMaze(Round &round) {
    round.remaining = 0;
    for (int cell = 0; cell < cellCount; ++cell) {
        const char tile = layout[cell / side][cell % side];
        round.pickups[cell] = tile == '.' || tile == 'o' ? tile : ' ';
        round.remaining += round.pickups[cell] != ' ';
    }
}

Cell pickGoal(const Round &round, const Distances &distance, const Distances &danger) {
    const Cell start = round.runner.to;
    if (round.step < round.poweredUntil) {
        Cell target = noCell;
        unsigned closest = 6;
        for (const Drone &drone : round.drones) {
            if (active(drone, round.step) && distance[drone.motion.to] < closest) {
                target = drone.motion.to;
                closest = distance[target];
            }
        }
        if (target != noCell) {
            return target;
        }
    }

    int best = 10000;
    Cell target = start;
    for (int cell = 0; cell < cellCount; ++cell) {
        const char pickup = round.pickups[cell];
        if (pickup == ' ' || distance[cell] == noCell) {
            continue;
        }
        int cost = 4 * distance[cell];
        if (round.step >= round.poweredUntil) {
            cost += 5 * std::max(0, 4 - danger[cell]);
            if (pickup == 'o' && danger[start] <= 5 && distance[cell] <= 7) {
                cost -= 16;
            }
        }
        if (cost < best) {
            best = cost;
            target = cell;
        }
    }
    return target;
}

Motion planRunner(const Round &round, const Distances &danger) {
    const Motion &runner = round.runner;
    const Cell start = runner.to;
    const Cell goal = pickGoal(round, distancesFrom({start}), danger);
    const Distances distance = distancesFrom({goal});
    Motion next{start, start, runner.facing};
    int best = 10000;
    for (unsigned dir = 0; dir < directions; ++dir) {
        const Cell cell = neighbors[start][dir];
        if (cell == noCell) {
            continue;
        }
        const auto revisits = std::count(round.recent.begin(), round.recent.end(), cell);
        int cost = 6 * distance[cell] + 7 * revisits;
        if (round.step >= round.poweredUntil && round.pickups[cell] != 'o') {
            cost += 9 * std::max(0, 3 - danger[cell]);
        }
        if (cost < best) {
            best = cost;
            next = {start, cell, static_cast<Direction>(dir)};
        }
    }
    return next;
}

Cell droneTarget(const Round &round, unsigned index) {
    const Motion &runner = round.runner;
    if (index == 2 && (round.step / 18) % 3 != 2) {
        return patrol[(round.step / 18) % 4];
    }
    Cell target = runner.from;
    if (index == 1) {
        target = runner.to;
        for (int ahead = 0; ahead < 2; ++ahead) {
            const Cell next = neighbors[target][static_cast<unsigned>(runner.facing)];
            if (next == noCell) {
                break;
            }
            target = next;
        }
    }
    return target;
}

Motion planDrone(const Round &round, unsigned index, const Distances &runnerDistance) {
    const Drone &drone = round.drones[index];
    const Motion &motion = drone.motion;
    const Cell start = motion.to;
    Motion next{start, start, motion.facing};
    if (round.step < drone.releaseAt || (!drone.returning && (round.step + index * 2) % 6 == 0)) {
        return next;
    }
    const bool fleeing = !drone.returning && round.step < round.poweredUntil;
    const Distances distance = fleeing ? runnerDistance
        : distancesFrom({drone.returning ? droneStarts[index] : droneTarget(round, index)});
    int best = 10000;
    for (unsigned offset = 0; offset < directions; ++offset) {
        const unsigned dir = (offset + index) % directions;
        const Cell cell = neighbors[start][dir];
        if (cell == noCell) {
            continue;
        }
        int cost = fleeing ? -static_cast<int>(distance[cell]) : distance[cell];
        if (!drone.returning && cell == motion.from && start != motion.from) {
            cost += cellCount;
        }
        if (cost < best) {
            best = cost;
            next = {start, cell, static_cast<Direction>(dir)};
        }
    }
    return next;
}

void pauseRound(Round &round, Pause pause) {
    round.pause = pause;
    round.resumeAt = round.step + (pause == Pause::Cleared ? 7 : hitSteps);
    round.runner.from = round.runner.to;
    for (auto &drone : round.drones) {
        drone.motion.from = drone.motion.to;
    }
}

void stepRound(Round &round) {
    if (round.pause != Pause::None) {
        if (round.step < round.resumeAt) {
            return;
        }
        if (round.lives == 0) {
            round.lives = startingLives;
            round.score = 0;
            refillMaze(round);
        } else if (round.pause == Pause::Cleared) {
            refillMaze(round);
        }
        placeActors(round, round.step);
        round.pause = Pause::None;
    }

    Motion &runner = round.runner;
    char &pickup = round.pickups[runner.to];
    if (pickup != ' ') {
        round.score += pickup == 'o' ? 50 : 10;
        if (pickup == 'o') {
            round.poweredUntil = round.step + powerSteps;
        }
        --round.remaining;
        pickup = ' ';
    }

    for (unsigned i = 0; i < droneCount; ++i) {
        Drone &drone = round.drones[i];
        const Motion &motion = drone.motion;
        if (drone.returning && motion.to == droneStarts[i]) {
            drone.returning = false;
            drone.releaseAt = round.step + 4;
        }
        const bool crossed = runner.from == motion.to && runner.to == motion.from;
        if (active(drone, round.step) && (runner.to == motion.to || crossed)) {
            if (round.step >= round.poweredUntil) {
                --round.lives;
                pauseRound(round, Pause::Hit);
                return;
            }
            drone.returning = true;
            round.score += 150;
        }
    }
    if (round.remaining == 0) {
        pauseRound(round, Pause::Cleared);
        return;
    }

    const auto threat = [&round](unsigned index) {
        const Drone &drone = round.drones[index];
        return active(drone, round.step) ? drone.motion.to : noCell;
    };
    const Distances danger = distancesFrom({threat(0), threat(1), threat(2)});
    round.recent[round.step % round.recent.size()] = runner.to;
    runner = planRunner(round, danger);
    const Distances runnerDistance = distancesFrom({runner.to});
    for (unsigned i = 0; i < droneCount; ++i) {
        round.drones[i].motion = planDrone(round, i, runnerDistance);
    }
}
}

char tile(int column, int row) {
    return column >= 0 && column < side && row >= 0 && row < side ? layout[row][column] : ' ';
}

const Round &advance(uint32_t elapsedMs) {
    static Round round{};
    const uint32_t step = elapsedMs / stepMs;
    if ((!round.lives && round.pause == Pause::None) || step < round.step) {
        round = {};
        round.lives = startingLives;
        refillMaze(round);
        placeActors(round, 0);
        stepRound(round);
    }
    while (round.step < step) {
        ++round.step;
        stepRound(round);
    }
    return round;
}
}
