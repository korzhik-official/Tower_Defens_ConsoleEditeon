// Лабораторная работа № 5. Последний рубеж. C++17, UTF-8.
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <list>
#include <limits>
#include <iterator>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

using namespace std;
constexpr int ROAD = 20;
constexpr int RADIUS = 4;
enum class Element { Lightning, Fire };

class Enemy {
    double position = 0;
protected:
    double baseSpeed;
public:
    static constexpr int maxHp = 3;
    int hp = maxHp;
    const int id, damage;
    const string name;

    Enemy(int number, int speed, int dmg, string kind)
        : baseSpeed(speed), id(number), damage(dmg), name(move(kind)) {}
    virtual ~Enemy() = default;
    virtual double speed() const = 0;
    virtual bool vulnerable(Element element) const = 0;
    double distance() const { return max(0.0, ROAD - position); }
    void advance() { position += speed(); }
    void hit() { hp -= maxHp / 3; }
};

class Goblin : public Enemy {
public:
    Goblin(int n, int s, int d) : Enemy(n, s, d, "Гоблин") {}
    double speed() const override { return baseSpeed; }
    bool vulnerable(Element) const override { return false; }
};

class Slime : public Enemy {
public:
    Slime(int n, int s, int d) : Enemy(n, s, d, "Слайм") {}
    double speed() const override { return hp < maxHp ? baseSpeed / 2 : baseSpeed; }
    bool vulnerable(Element e) const override { return e == Element::Lightning; }
};

class Ent : public Enemy {
public:
    Ent(int n, int s, int d) : Enemy(n, s, d, "Энт") {}
    double speed() const override { return hp < maxHp ? baseSpeed * 2 : baseSpeed; }
    bool vulnerable(Element e) const override { return e == Element::Fire; }
};

using Target = shared_ptr<Enemy>;
using Group = vector<Target>;
using Wave = vector<unique_ptr<Enemy>>;

class WaveGenerator {
    int nextId = 1;

    static int parameter(const string& token, const string& suffix) {
        auto end = token.find(suffix);
        if (end == string::npos || end == 0 || end + suffix.size() != token.size()
            || token.find_first_not_of("0123456789") != end)
            throw invalid_argument("Ошибка параметра " + token);
        int value = stoi(token.substr(0, end));
        if (value <= 0) throw invalid_argument("Ожидалось положительное число");
        return value;
    }

    unique_ptr<Enemy> parse(const string& item) {
        auto a = item.find(':');
        auto b = item.find(':', a == string::npos ? 0 : a + 1);
        if (a == string::npos || b == string::npos)
            throw invalid_argument("Ошибка описания врага " + item);
        string kind = item.substr(0, a);
        int s = parameter(item.substr(a + 1, b - a - 1), "spd");
        int d = parameter(item.substr(b + 1), "dmg");
        if (kind == "goblin") return make_unique<Goblin>(nextId++, s, d);
        if (kind == "slime") return make_unique<Slime>(nextId++, s, d);
        if (kind == "ent") return make_unique<Ent>(nextId++, s, d);
        throw invalid_argument("Неизвестный вид " + kind);
    }
public:
    Wave generate(const string& line) {
        Wave wave;
        size_t start = 0;
        while (true) {
            auto end = line.find(';', start);
            wave.push_back(parse(line.substr(start, end - start)));
            if (end == string::npos) break;
            start = end + 1;
        }
        return wave;
    }
};

class WaveQueue {
    list<string> lines;
    WaveGenerator generator;
public:
    WaveQueue(initializer_list<string> level) {
        // Обратный обход сохраняет порядок волн при вставке в начало.
        for (auto it = level.end(); it != level.begin(); )
            lines.push_front(*--it);
    }
    size_t remaining() const { return lines.size(); }
    Wave take() {
        Wave wave = generator.generate(lines.front());
        lines.pop_front();
        return wave;
    }
};

struct InRadius {
    double radius;
    bool operator()(const Target& e) const { return e->distance() <= radius; }
};

struct Dead {
    bool operator()(const Target& e) const { return e->hp <= 0; }
};

struct Closer {
    bool operator()(const Target& a, const Target& b) const {
        return a->distance() < b->distance();
    }
};
struct Tougher {
    bool operator()(const Target& a, const Target& b) const { return a->hp > b->hp; }
};
struct Faster {
    bool operator()(const Target& a, const Target& b) const {
        return a->speed() > b->speed();
    }
};

class ElementAttack {
    Element element;
    set<int> weakened; // Постоянные номера не меняются при удалении соседей.
public:
    explicit ElementAttack(Element type) : element(type) {}
    bool operator()(const Target& e) const { return e->vulnerable(element); }
    bool marked(int id) const { return weakened.count(id) != 0; }
    void strike(const Target& e) {
        if (marked(e->id)) e->hp = 0;
        else {
            e->hit();
            weakened.insert(e->id);
        }
    }
    void clear() { weakened.clear(); }
};

class Radar {
    // weak_ptr не продлевает жизнь цели. С shared_ptr радар удерживал бы
    // удалённого врага, и lock() слабой ссылки не показал бы потерю цели.
    vector<pair<int, weak_ptr<Enemy>>> tracks;
public:
    void watch(const Target& e) { tracks.emplace_back(e->id, e); }
    void show() {
        cout << "\nРадар (номер для выбора указан слева)\n";
        int number = 0;
        InRadius visible{ROAD}, nearTower{RADIUS};
        for (auto it = tracks.begin(); it != tracks.end(); ) {
            auto e = it->second.lock();
            if (!e) {
                cout << "ID " << it->first << " — цель потеряна\n";
                it = tracks.erase(it);
                continue;
            }
            if (visible(e)) {
                cout << ++number << ") " << e->name << " ID " << e->id
                     << " | до башни " << e->distance() << " | скорость " << e->speed()
                     << " | здоровье " << e->hp << " | урон " << e->damage;
                if (nearTower(e)) cout << " | в зоне удара";
                cout << '\n';
            }
            ++it;
        }
        if (!number) cout << "Поле свободно.\n";
    }
};

class Field {
    Group enemies;
public:
    const Group& all() const { return enemies; }
    Target at(int number) const {
        if (number < 1) throw out_of_range("Неверный номер");
        return enemies.at(static_cast<size_t>(number - 1));
    }
    void add(Wave wave, Radar& radar) {
        for (auto& e : wave) {
            enemies.emplace_back(move(e));
            radar.watch(enemies.back());
        }
    }
    int advance(int towerHp) {
        for (const auto& e : enemies) {
            e->advance();
            if (e->distance() == 0) {
                cout << e->name << " ID " << e->id << " наносит башне "
                     << e->damage << " урона.\n";
                towerHp = max(0, towerHp - e->damage);
                e->hp = 0;
            }
        }
        cleanup();
        return towerHp;
    }
    void cleanup() {
        enemies.erase(remove_if(enemies.begin(), enemies.end(), Dead{}), enemies.end());
    }
};

struct EndInput {};
int readNumber(const string& prompt, int low, int high) {
    string line;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) throw EndInput{};
        istringstream input(line);
        int value;
        string extra;
        if (input >> value && !(input >> extra) && value >= low && value <= high)
            return value;
        cout << "Введите целое число от " << low << " до " << high << ".\n";
    }
}

struct Kill {
    void operator()(const Target& e) const { e->hp = 0; }
};

class Tower {
    Target target;
    ElementAttack fire{Element::Fire}, lightning{Element::Lightning};
    int strategy = 1;

    void single(const Field& field) {
        cout << "Наведение  1 — ближайший, 2 — самый здоровый, 3 — самый быстрый\n";
        int choice = readNumber("Стратегия (0 — оставить " + to_string(strategy) + ") > ", 0, 3);
        if (choice) strategy = choice;
        Group candidates = field.all();
        if (strategy == 1) stable_sort(candidates.begin(), candidates.end(), Closer{});
        if (strategy == 2) stable_sort(candidates.begin(), candidates.end(), Tougher{});
        if (strategy == 3) stable_sort(candidates.begin(), candidates.end(), Faster{});
        target = candidates.front();
        cout << "Предлагается " << target->name << " ID " << target->id << ".\n";
        while (true) {
            int n = readNumber("0 — подтвердить, другой номер — строка радара > ", 0, numeric_limits<int>::max());
            if (!n) break;
            try {
                target = field.at(n);
                break;
            } catch (const out_of_range&) {
                cout << "враг номер " << n << " не найден — цель потеряна из виду\n";
            }
        }
        auto it = find(candidates.begin(), candidates.end(), target);
        for_each(it, it + 1, Kill{});
        target.reset();
    }

    void mass(const Group& enemies, ElementAttack& attack) {
        cout << "Уязвимых целей " << count_if(enemies.begin(), enemies.end(), cref(attack)) << '\n';
        for_each(enemies.begin(), enemies.end(), [&](const Target& e) {
            if (attack(e)) attack.strike(e);
        });
    }
public:
    int hp = 10;
    bool weakened(int id) const { return fire.marked(id) || lightning.marked(id); }
    void nextWave() { fire.clear(); lightning.clear(); }
    void attack(const Field& field) {
        const auto& enemies = field.all();
        cout << "1 — точечный выстрел, 2 — молния, 3 — огонь, 4 — зона (4 клетки)\n";
        switch (readNumber("Атака > ", 1, 4)) {
            case 1: single(field); break;
            case 2: mass(enemies, lightning); break;
            case 3: mass(enemies, fire); break;
            case 4: {
                Group nearby;
                copy_if(enemies.begin(), enemies.end(), back_inserter(nearby), InRadius{RADIUS});
                for_each(nearby.begin(), nearby.end(), [](const Target& e) { e->hit(); });
                cout << "Целей в зоне удара — " << nearby.size() << "\n";
                break;
            }
        }
    }
};

class Game {
    WaveQueue waves;
    Field field;
    Tower tower;
    Radar radar;

    void summary() const {
        int goblins = 0, slimes = 0, ents = 0, total = 0;
        string marked;
        for (const auto& e : field.all()) {
            if (e->name == "Гоблин") ++goblins;
            if (e->name == "Слайм") ++slimes;
            if (e->name == "Энт") ++ents;
            total += e->hp;
            if (tower.weakened(e->id)) marked += " " + to_string(e->id);
        }
        cout << "\nБашня " << tower.hp << "/10 | волн в очереди " << waves.remaining()
             << " | на поле " << field.all().size() << "\nГоблинов " << goblins
             << ", слаймов " << slimes << ", энтов " << ents
             << " | общее здоровье врагов " << total
             << "\nОслаблены (ID)" << (marked.empty() ? " нет" : marked) << "\n";
    }
public:
    Game(initializer_list<string> level) : waves(level) {}
    void run() {
        cout << "ПОСЛЕДНИЙ РУБЕЖ\nМолния бьёт слаймов, огонь — энтов. "
                "Повторный удар той же стихией добивает цель.\n";
        int wave = 0, turn = 0;
        while (waves.remaining() || !field.all().empty()) {
            if (field.all().empty()) {
                tower.nextWave();
                field.add(waves.take(), radar);
                cout << "\n=== Волна " << ++wave << " ===\n";
            }
            cout << "\nХод " << ++turn << " | здоровье башни " << tower.hp << '\n';
            tower.hp = field.advance(tower.hp);
            radar.show();
            if (tower.hp > 0 && !field.all().empty()) {
                tower.attack(field);
                field.cleanup();
                radar.show();
            }
            summary();
            if (!tower.hp) {
                cout << "Поражение! Башня пала.\n";
                return;
            }
        }
        cout << "Победа! Все волны отбиты.\n";
    }
};

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    try {
        Game game{
            "slime:2spd:2dmg;goblin:4spd:1dmg;ent:1spd:8dmg",
            "goblin:5spd:2dmg;slime:4spd:3dmg;slime:3spd:2dmg;ent:2spd:5dmg;goblin:4spd:2dmg",
            "ent:3spd:6dmg;slime:5spd:3dmg;goblin:6spd:2dmg;ent:2spd:5dmg;"
            "slime:4spd:3dmg;goblin:5spd:2dmg;ent:2spd:4dmg"
        };
        game.run();
    } catch (const EndInput&) {
        cout << "\nВвод завершён.\n";
    } catch (const exception& error) {
        cerr << "Ошибка загрузки уровня — " << error.what() << '\n';
        return 1;
    }
}
