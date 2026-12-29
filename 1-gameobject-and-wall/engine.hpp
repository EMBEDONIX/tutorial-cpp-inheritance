// engine.hpp: a small turn-based dungeon game for the terminal.
//
// The engine knows two base classes and nothing below them:
//   GameObject (gameobject.hpp): name(), symbol(), position(), place(Position), move_by(dx, dy), blocks()
//   Creature   (creature.hpp):   playable(), health(), alive(), take_damage(int), heal(int), stealth(),
//                                range(), can_attack(), attack() (spends energy or mana, returns the damage), weapon(), rest()
// Game(roster, scenery): the heroes to choose from and their enemies, and the objects on the board. Game::level is the map.
//
// How to play:
//   pick a hero by its letter
//   move with the arrow keys, attack the nearest enemy in reach with space, quit with q
//   you win when your hero goes out through the green door, and every enemy you defeat on the way gives you points
//
// Enemies patrol their rooms until they see you, then they come after you. With stealth you get closer before that happens,
// and an enemy with stealth stays hidden until you get close. An enemy in front of the exit guards it and never leaves.
// You slowly heal while nobody is after you.
//
// There is no randomness, so the same keys always give the same game.
//
// More levels, potions and a key come later in the series. The engine looks for these functions and works without them:
//   GameObject:  touch(Creature&), used(), is_key()
//   Creature:    carries(), use(), next_step(Position hero, bool sees_hero)
#pragma once

#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <conio.h>
#include <io.h>
#include <process.h>
#else
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

#include "creature.hpp"
#include "gameobject.hpp"

class Game {
public:
    static constexpr int size = 15;
    // four rooms, and each one leads to the next
    static constexpr const char* level[size] = {
        ".......#.......", ".......#.......", ".......#.......", "...............", ".......#.......",
        ".......#.......", ".......#.......", "###.#######.###", ".......#.......", ".......#.......",
        ".......#.......", ".......#.......", ".......#.......", ".......#.......", ".......#.......",
    };

    Game(std::vector<std::unique_ptr<Creature>> roster, std::vector<std::unique_ptr<GameObject>> scenery)
        : roster_(std::move(roster)), scenery_(std::move(scenery)) {}

    // The exit is a door in the outer wall, so its x or y is -1 or 15. Without an exit you have to defeat all foes.
    void add_level(std::vector<std::unique_ptr<Creature>> foes, std::vector<std::unique_ptr<GameObject>> scenery, Position entry, Position exit = nowhere) {
        levels_.push_back({std::move(foes), std::move(scenery), entry, exit});
    }

    void run() {
        Terminal terminal;
        Creature* hero = choose_hero();
        if (!hero) { terminal.farewell = "Bye."; return; }
        if (!setup(hero, terminal.farewell)) return;
        while (true) {
            if (hero->alive() && level_done() && next_level()) continue;
            if (!hero->alive() || level_done()) {
                std::string end = hero->alive() ? "You win" : "Game over. The " + hero->name() + " has fallen";
                end += " with " + std::to_string(score_) + " of " + std::to_string(best_) + " points.";
                say(end);
                draw(end + "  Press any key.");
                read_key();
                terminal.farewell = end;
                return;
            }
            draw(carried(*hero).empty() ? "arrows move, space attacks, q quits" : "arrows move, space attacks, u uses the " + carried(*hero) + ", q quits");
            int key = read_key();
            if (key == 'q' || key == EOF) { terminal.farewell = "Bye."; return; }
            if (!hero_turn(key)) continue;   // unknown key or a wall, costs no turn
            if (level_done()) continue;
            foes_turn();
            look_around();
            for (auto& c : roster_) if (c->alive()) c->rest();
            if (hero->alive() && !hunted() && level_ == 1) hero->heal(3);   // potions from level 2 on
            ++turn_;
        }
    }

private:
    static constexpr int sight = 3;
    static constexpr int patience = 6;    // turns a foe keeps searching
    static constexpr int exit_points = 50;
    static constexpr int break_heals = 50;
    static constexpr Position nowhere{-1, -1};
    static constexpr const char* nobody = "No foe in reach.";
    static constexpr int log_kept = 100;

    // raw keys, no cursor, alternate screen. Has to be undone on Ctrl+C too.
    struct Terminal {
        std::string farewell;
        Terminal() {
            console_on();
            std::signal(SIGINT, stopped);
            std::signal(SIGTERM, stopped);
#ifndef _WIN32
            std::signal(SIGHUP, stopped);
#endif
            std::cout << "\x1b[?1049h\x1b[?25l" << std::flush;
        }
        ~Terminal() {
            restore();
            if (!farewell.empty()) std::cout << farewell << "\n" << std::flush;
        }
        static void restore() {
            static const char back[] = "\x1b[?25h\x1b[?1049l";
            std::fflush(stdout);
            write_now(back, sizeof back - 1);
            console_off();
        }
        static void stopped(int signal) { restore(); _exit(128 + signal); }
    };

    enum Key { up = 1000, down, left, right };

    struct Level {
        std::vector<std::unique_ptr<Creature>> foes;
        std::vector<std::unique_ptr<GameObject>> scenery;
        Position entry, exit;
    };

    struct Patrol {
        Creature* foe;
        int x0, y0, direction, step;   // direction 0: a guard, it stays
        int points;             // its health at the start
        bool alerted = false;   // saw the hero or got hit, stealth doesn't help anymore
        int search = 0;         // turns left
        bool hidden = false;
        bool heard = false;
    };

#ifdef _WIN32
    // Windows needs the escape codes switched on
    static DWORD& saved() { static DWORD mode = 0; return mode; }
    static bool& changed() { static bool c = false; return c; }
    static void console_on() {
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        if (GetConsoleMode(out, &saved()))
            changed() = SetConsoleMode(out, saved() | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
    }
    static void console_off() {
        if (changed()) SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), saved());
    }
    static void write_now(const char* text, unsigned size) {
        if (_write(1, text, size) < 0) {}
    }
    static int console_columns() {
        CONSOLE_SCREEN_BUFFER_INFO info;
        return GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info) ? info.srWindow.Right - info.srWindow.Left + 1 : 80;
    }

    static int read_key() {
        if (!_isatty(0)) return std::getchar();
        int c = _getch();
        if (c == 3) return 'q';   // Ctrl+C
        if (c != 0 && c != 224) return c;
        switch (_getch()) {
            case 72: return up;
            case 80: return down;
            case 77: return right;
            case 75: return left;
            default: return 0;
        }
    }
#else
    static termios& saved() { static termios t{}; return t; }
    static bool& changed() { static bool c = false; return c; }
    static void console_on() {
        if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &saved()) != 0) return;
        termios t = saved();
        t.c_lflag &= ~(ICANON | ECHO);
        changed() = tcsetattr(STDIN_FILENO, TCSANOW, &t) == 0;
    }
    static void console_off() {
        if (changed()) tcsetattr(STDIN_FILENO, TCSANOW, &saved());
    }
    static void write_now(const char* text, std::size_t size) {
        if (write(STDOUT_FILENO, text, size) < 0) {}
    }
    static int console_columns() {
        winsize w{};
        return ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_col > 0 ? w.ws_col : 80;
    }

    static int read_key() {
        int c = std::getchar();
        if (c != 27) return c;
        if (std::getchar() != '[') return 0;
        switch (std::getchar()) {
            case 'A': return up;
            case 'B': return down;
            case 'C': return right;
            case 'D': return left;
            default: return 0;
        }
    }
#endif

    Creature* choose_hero() {
        std::string message;
        while (true) {
            std::cout << "\x1b[H\x1b[2J" << "DUNGEON\n\nChoose your hero:\n";
            std::string shown;
            for (auto& c : roster_) {
                if (shown.find(c->symbol()) != std::string::npos) continue;   // every kind once
                shown += c->symbol();
                std::cout << "  " << c->symbol() << "  " << c->name() << (c->playable() ? "" : "  (not playable)") << "\n";
            }
            std::cout << "\n" << message << "\n" << std::flush;
            int key = read_key();
            if (key == 'q' || key == EOF) return nullptr;
            if (key < 0 || key > 255) continue;   // arrow keys
            for (auto& c : roster_) {
                if (std::toupper(static_cast<unsigned char>(key)) != c->symbol()) continue;
                if (c->playable()) return c.get();
                message = "The " + c->name() + " is not playable.";
            }
        }
    }

    bool setup(Creature* hero, std::string& problem) {
        static const int spots[6][2] = {{12, 2}, {12, 12}, {2, 2}, {14, 12}, {12, 5}, {2, 5}};   // two per room, none in the hero's room
        std::erase_if(roster_, [hero](auto& c) { return c->playable() && c.get() != hero; });   // the heroes nobody picked
        int foes = static_cast<int>(roster_.size()) - 1;
        if (foes > 6) { problem = "This dungeon has room for 6 foes, the roster has " + std::to_string(foes) + "."; return false; }
        hero->place({2, 12});
        exit_ = {size, 12};
        int i = 0;
        for (auto& c : roster_)
            if (c.get() != hero) {
                c->place({spots[i][0], spots[i][1]});
                add_patrol(*c);
                ++i;
            }
        best_ += exit_points;
        for (auto& level : levels_) {
            if (has_exit(level.exit)) best_ += exit_points;
            for (auto& c : level.foes) best_ += c->health();
        }
        for (auto& p : patrols_) best_ += p.points;
        hero_ = hero;
        log_ = {"The " + hero->name() + " enters the dungeon."};
        return true;
    }

    // optional functions, they come later in the series
    template <class Object> static std::string touch(Object& o, Creature& by) {   // returns a line for the log
        if constexpr (requires { o.touch(by); }) return o.touch(by); else return "";
    }
    template <class Object> static bool used_up(const Object& o) {
        if constexpr (requires { o.used(); }) return o.used(); else return false;
    }
    template <class Object> static bool is_key(const Object& o) {
        if constexpr (requires { o.is_key(); }) return o.is_key(); else return false;
    }
    template <class Fighter> static std::string carried(const Fighter& c) {
        if constexpr (requires { c.carries(); }) return c.carries(); else return "";
    }
    template <class Fighter> static std::string use_item(Fighter& c) {
        if constexpr (requires { c.use(); }) return c.use(); else return "";
    }
    // false if the engine should move it
    template <class Fighter> bool own_step(Fighter& c, bool sees_hero) {
        if constexpr (requires { c.next_step(Position{}, true); }) {
            Position from = c.position(), to = c.next_step(hero_->position(), sees_hero);
            if (to.x == from.x && to.y == from.y) return false;
            step_towards(c, to);
            return true;
        } else return false;
    }

    static bool same(Position a, Position b) { return a.x == b.x && a.y == b.y; }
    static bool has_exit(Position exit) { return !same(exit, nowhere); }
    bool level_done() const { return has_exit(exit_) ? same(hero_->position(), exit_) : foes_left() == 0; }
    bool locked() const { return std::any_of(scenery_.begin(), scenery_.end(), [](auto& o) { return is_key(*o); }); }

    void add_patrol(Creature& c) {
        Position at = c.position();
        bool guard = std::abs(at.x - exit_.x) + std::abs(at.y - exit_.y) == 1;
        patrols_.push_back({&c, at.x, at.y, guard ? 0 : at.x > size / 2 ? -1 : 1, 0, c.health()});
        patrols_.back().hidden = c.stealth() > 0;
    }

    bool next_level() {
        if (has_exit(exit_)) score_ += exit_points;
        if (level_ > levels_.size()) return false;
        Level& next = levels_[level_ - 1];
        ++level_;
        std::erase_if(roster_, [this](auto& c) { return c.get() != hero_; });
        scenery_ = std::move(next.scenery);
        patrols_.clear();
        exit_ = next.exit;
        for (auto& c : next.foes) {
            add_patrol(*c);
            roster_.push_back(std::move(c));
        }
        hero_->place(next.entry);
        hero_->heal(break_heals);
        say("The " + hero_->name() + " enters level " + std::to_string(level_) + ".");
        return true;
    }

    Creature* creature_at(int x, int y) const {
        for (auto& c : roster_) if (c->alive() && c->position().x == x && c->position().y == y) return c.get();
        return nullptr;
    }

    GameObject* object_at(int x, int y) const {
        if (Creature* c = creature_at(x, y)) return c;
        for (auto& o : scenery_) if (o->position().x == x && o->position().y == y) return o.get();
        return nullptr;
    }

    bool free(int x, int y) const {
        if (x < 0 || y < 0 || x >= size || y >= size) return false;
        GameObject* o = object_at(x, y);
        return !o || !o->blocks();
    }

    static int distance(const GameObject& a, const GameObject& b) {
        return std::max(std::abs(a.position().x - b.position().x), std::abs(a.position().y - b.position().y));
    }

    // Bresenham. Creatures don't block the view.
    bool clear_view(const GameObject& a, const GameObject& b) const {
        int x0 = a.position().x, y0 = a.position().y, x1 = b.position().x, y1 = b.position().y;
        int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
        while (true) {
            if ((x0 != a.position().x || y0 != a.position().y) && (x0 != x1 || y0 != y1))
                for (auto& o : scenery_) if (o->blocks() && o->position().x == x0 && o->position().y == y0) return false;
            if (x0 == x1 && y0 == y1) return true;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }

    bool detects(const Patrol& p) const {
        int radius = p.alerted ? sight : std::max(1, sight - hero_->stealth());
        return distance(*p.foe, *hero_) <= radius && clear_view(*p.foe, *hero_);
    }

    // for foes with stealth, they hide again after the search
    void look_around() {
        for (auto& p : patrols_) {
            if (!p.foe->alive() || p.foe->stealth() == 0) continue;
            int away = distance(*p.foe, *hero_);
            bool view = clear_view(*p.foe, *hero_);
            if (view && away <= std::max(1, sight - p.foe->stealth())) p.hidden = false;
            else if (p.search == 0) p.hidden = true;
            if (!p.hidden) p.heard = false;
            else if (view && away <= sight && !p.heard) { p.heard = true; say("The " + hero_->name() + " hears quiet steps."); }
        }
    }

    bool hidden(const Creature& c) const {
        for (auto& p : patrols_) if (p.foe == &c) return p.hidden && c.alive();
        return false;
    }

    bool hunted() const {
        for (auto& p : patrols_) if (p.foe->alive() && (p.search > 0 || detects(p))) return true;
        return false;
    }

    int foes_left() const {
        int n = 0;
        for (auto& c : roster_) if (c.get() != hero_ && c->alive()) ++n;
        return n;
    }

    void strike(Creature& from, Creature& to) {
        if (!from.can_attack()) { say("The " + from.name() + " is too tired to attack."); return; }
        int damage = from.attack();
        to.take_damage(damage);
        if (&from == hero_)
            for (auto& p : patrols_) if (p.foe == &to) {
                p.alerted = true;
                p.search = patience;
                if (!to.alive()) score_ += p.points;
            }
        say("The " + from.name() + " hits the " + to.name() + " with a " + from.weapon() + ": " + std::to_string(damage) +
            " damage." + (to.alive() ? "" : " The " + to.name() + " is defeated."));
    }

    Creature* nearest_foe_in_reach() const {
        Creature* best = nullptr;
        for (auto& c : roster_)
            if (c.get() != hero_ && c->alive() && !hidden(*c) && distance(*hero_, *c) <= hero_->range() && clear_view(*hero_, *c) &&
                (!best || distance(*hero_, *c) < distance(*hero_, *best)))
                best = c.get();
        return best;
    }

    bool hero_turn(int key) {
        int dx = 0, dy = 0;
        switch (key) {
            case up: dy = -1; break;
            case down: dy = 1; break;
            case left: dx = -1; break;
            case right: dx = 1; break;
            case ' ': {
                Creature* target = nearest_foe_in_reach();
                if (!target) { say(nobody); return true; }
                strike(*hero_, *target);
                return true;
            }
            case 'u': {
                std::string line = use_item(*hero_);
                if (!line.empty()) say(line);
                return !line.empty();
            }
            default: return false;
        }
        int nx = hero_->position().x + dx, ny = hero_->position().y + dy;
        if (Creature* other = creature_at(nx, ny)) { strike(*hero_, *other); return true; }
        GameObject* object = object_at(nx, ny);
        if (same({nx, ny}, exit_)) {
            if (locked()) { say("The exit is locked. You need the key."); return false; }
            hero_->move_by(dx, dy);
            return true;
        }
        if (!free(nx, ny)) {
            std::string line = object ? touch(*object, *hero_) : "";   // e.g. a closed door
            if (!line.empty()) say(line);
            return false;
        }
        hero_->move_by(dx, dy);
        if (object) {
            std::string line = touch(*object, *hero_);
            if (!line.empty()) say(line);
            std::erase_if(scenery_, [](auto& o) { return used_up(*o); });
        }
        return true;
    }

    // BFS from the goal back to c
    void step_towards(Creature& c, Position to) {
        static constexpr int moves[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        std::vector<int> steps(size * size, -1);
        std::vector<Position> next = {to};
        if (to.x < 0 || to.y < 0 || to.x >= size || to.y >= size) return;
        steps[to.y * size + to.x] = 0;
        for (std::size_t i = 0; i < next.size(); ++i) {
            Position at = next[i];
            for (auto& m : moves) {
                int x = at.x + m[0], y = at.y + m[1];
                if (same({x, y}, c.position())) { c.move_by(-m[0], -m[1]); return; }
                if (!free(x, y) || steps[y * size + x] >= 0) continue;
                steps[y * size + x] = steps[at.y * size + at.x] + 1;
                next.push_back({x, y});
            }
        }
    }

    // ranged foes keep their distance
    bool step_away(Creature& c) {
        int x = c.position().x, y = c.position().y, hx = hero_->position().x, hy = hero_->position().y;
        int best = std::abs(x - hx) + std::abs(y - hy), dx = 0, dy = 0;
        static constexpr int moves[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        for (auto& m : moves) {
            int gap = std::abs(x + m[0] - hx) + std::abs(y + m[1] - hy);
            if (gap > best && free(x + m[0], y + m[1])) { best = gap; dx = m[0]; dy = m[1]; }
        }
        if (dx == 0 && dy == 0) return false;
        c.move_by(dx, dy);
        return true;
    }

    void patrol(Patrol& p) {
        static const int offsets[] = {0, 1, 2, 1};
        Creature& c = *p.foe;
        int tx = p.x0 + p.direction * offsets[p.step % 4];
        if (c.position().x == tx && c.position().y == p.y0) { ++p.step; tx = p.x0 + p.direction * offsets[p.step % 4]; }
        step_towards(c, {tx, p.y0});
    }

    // patrols move every second turn, hunters move every turn but strike only every second one
    void foes_turn() {
        bool second = turn_ % 2 == 0;
        for (auto& p : patrols_) {
            Creature* c = p.foe;
            if (!c->alive() || !hero_->alive()) continue;
            bool sees = detects(p);
            if (sees) { p.alerted = true; p.search = patience; }
            else if (p.search > 0) --p.search;
            else { if (second && p.direction != 0 && !own_step(*c, false)) patrol(p); continue; }
            int away = distance(*c, *hero_);
            bool reaches = sees && away <= c->range();
            if (reaches && second && c->can_attack()) { strike(*c, *hero_); continue; }
            if (p.direction == 0) continue;
            if (own_step(*c, sees)) continue;
            if (reaches && c->range() > 1) { if (away < c->range()) step_away(*c); continue; }
            if (!reaches) step_towards(*c, hero_->position());
        }
    }

    void say(const std::string& line) {
        if (!log_.empty() && log_.back() == line && line == nobody) return;
        log_.push_back(line);
        if (log_.size() > log_kept) log_.erase(log_.begin());
    }

    static int log_width() {
        return std::clamp(console_columns() - 36, 30, 72);
    }

    // word wrap
    std::vector<std::string> log_lines(int width) const {
        std::vector<std::string> lines;
        for (auto& entry : log_) {
            std::string rest = entry, indent;
            while (static_cast<int>(indent.size() + rest.size()) > width) {
                int room = width - static_cast<int>(indent.size());
                std::size_t cut = rest.rfind(' ', room);
                if (cut == std::string::npos || cut == 0) cut = room;
                lines.push_back(indent + rest.substr(0, cut));
                rest = rest.substr(rest[cut] == ' ' ? cut + 1 : cut);
                indent = "  ";
            }
            lines.push_back(indent + rest);
        }
        return lines;
    }

    static std::string colored(char symbol, const char* color) { return std::string(color) + symbol + "\x1b[0m"; }

    std::string door(const std::string& bar) const {
        if (same(hero_->position(), exit_)) return colored(hero_->symbol(), "\x1b[32m") + bar.substr(1);
        return (locked() ? "\x1b[1;31m" : "\x1b[1;32m") + bar + "\x1b[0m";
    }
    std::string side_wall(int x, int y) const { return same({x, y}, exit_) ? door("|") : "|"; }
    std::string wall(int y) const {   // top and bottom
        std::string line = "+";
        for (int x = 0; x < size; ++x) line += same({x, y}, exit_) ? door("--") : "--";
        return line + "+";
    }

    void draw(const std::string& footer) const {
        std::vector<std::string> board = {wall(-1)};
        for (int y = 0; y < size; ++y) {
            std::string row = side_wall(-1, y);
            for (int x = 0; x < size; ++x) {
                GameObject* o = object_at(x, y);
                if (Creature* c = creature_at(x, y); c && hidden(*c)) o = nullptr;
                if (!o) row += " \x1b[2m.\x1b[0m";
                else if (o == hero_) row += " " + colored(o->symbol(), "\x1b[32m");
                else if (creature_at(x, y)) row += " " + colored(o->symbol(), "\x1b[31m");
                else row += " " + colored(o->symbol(), o->blocks() ? "\x1b[90m" : "\x1b[33m");
            }
            board.push_back(row + side_wall(size, y));
        }
        board.push_back(wall(size));

        std::vector<std::string> side;
        for (auto& c : roster_) {
            if (hidden(*c)) continue;
            const char* color = c.get() == hero_ ? "\x1b[32m" : c->alive() ? "\x1b[31m" : "\x1b[2m";
            side.push_back(colored(c->symbol(), color) + " " + c->name() + "  " +
                           (c->alive() ? std::to_string(c->health()) + " HP" : "defeated") + (c.get() == hero_ ? "  (you)" : ""));
        }
        side.push_back("");
        side.push_back("Game log");
        std::vector<std::string> lines = log_lines(log_width());
        std::size_t room = board.size() - side.size();
        for (std::size_t i = lines.size() > room ? lines.size() - room : 0; i < lines.size(); ++i) side.push_back(lines[i]);

        // \x1b[H top left, \x1b[K clear line, \x1b[J clear rest
        std::string out = "\x1b[HDUNGEON  ";
        if (!levels_.empty()) out += "level " + std::to_string(level_) + " of " + std::to_string(levels_.size() + 1) + "  ";
        out += "turn " + std::to_string(turn_) + "    Goal: " + (!has_exit(exit_) ? "defeat them all" : locked() ? "find the key" : "reach the exit");
        out += "    Score: " + std::to_string(score_) + "\x1b[K\n\x1b[K\n";
        for (std::size_t i = 0; i < board.size(); ++i) out += board[i] + "   " + (i < side.size() ? side[i] : "") + "\x1b[K\n";
        out += "\x1b[K\n" + footer + "\x1b[K\x1b[J";   // no newline here, it would scroll
        std::cout << out << std::flush;
    }

    std::vector<std::unique_ptr<Creature>> roster_;
    std::vector<std::unique_ptr<GameObject>> scenery_;
    std::vector<Patrol> patrols_;
    std::vector<Level> levels_;   // the levels after the first
    std::vector<std::string> log_;
    Creature* hero_ = nullptr;
    int turn_ = 1;
    std::size_t level_ = 1;
    Position exit_ = nowhere;
    int score_ = 0, best_ = 0;
};
