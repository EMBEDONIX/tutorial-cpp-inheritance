#include <memory>
#include <utility>
#include <vector>

#include "engine.hpp"
#include "creature.hpp"
#include "gameobject.hpp"
#include "melee.hpp"
#include "ranged.hpp"
#include "wall.hpp"

int main() {
    std::vector<std::unique_ptr<GameObject>> scenery;
    for (int y = 0; y < Game::size; ++y) {
        for (int x = 0; x < Game::size; ++x) {
            if (Game::level[y][x] == '#') {
                scenery.emplace_back(std::make_unique<Wall>())->place({x, y});
            }
        }
    }

    std::vector<std::unique_ptr<Creature>> roster;
    roster.push_back(std::make_unique<Warrior>());
    roster.push_back(std::make_unique<Rogue>());
    roster.push_back(std::make_unique<Mage>());
    roster.push_back(std::make_unique<Rogue>(Kind::monster));
    roster.push_back(std::make_unique<Mage>(Kind::monster));
    roster.push_back(std::make_unique<Goblin>());
    roster.push_back(std::make_unique<Goblin>());

    Game game(std::move(roster), std::move(scenery));
    game.run();
    return 0;
}
