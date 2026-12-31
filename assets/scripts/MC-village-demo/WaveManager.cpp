#include <iostream>
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"
#include "scripts/MC-village-demo/BarrierManager.h"
#include "scripts/MC-village-demo/GolemManager.h"
#include "scripts/MC-village-demo/ScriptHelper.h"
#include "scripts/MC-village-demo/VillagerManager.h"
#include "scripts/MC-village-demo/ZombieManager.h"

// sits on a GameObject: decides when the zombies come. The key is ToggleWave in input.yaml
// idle: no zombies, time to build. The key starts the wave
// running: until all zombies are dead (won, the next wave is bigger) or all villagers are (lost). The key stops it and resets everything
struct WaveManager : Script {
    int morePerWave = 100;    // the first wave has the count of the ZombieManager, every next one this many more

    int  wave    = 1;
    bool running = false;
    bool lost    = false;     // the zombies stay and roam, until the key is pressed
    ZombieManager*   zombies   = nullptr;
    VillagerManager* villagers = nullptr;
    GolemManager*    golems    = nullptr;   // these two stay null in a scene without them
    BarrierManager*  barriers  = nullptr;

    void fields(Fields& f) override {
        f.add("morePerWave", morePerWave);
    }

    void start() override {
        const EntityObjects* zombiePool   = findPool(world().active(), "zombies");
        const EntityObjects* villagerPool = findPool(world().active(), "villagers");
        if (zombiePool)   zombies   = zombiePool->getComponent<ZombieManager>();
        if (villagerPool) villagers = villagerPool->getComponent<VillagerManager>();
        const EntityObjects* golemPool   = findPool(world().active(), "golems");
        const EntityObjects* barrierPool = findPool(world().active(), "barriers");
        if (golemPool)   golems   = golemPool->getComponent<GolemManager>();
        if (barrierPool) barriers = barrierPool->getComponent<BarrierManager>();
        if (!zombies || !villagers) std::cerr << "[WaveManager] the scene needs \"zombies\" with a ZombieManager and \"villagers\" with a VillagerManager\n";
        else                        std::cout << "[Wave] press space to start wave " << wave << "\n";
    }

    void tick(float /*dt*/) override {
        if (!zombies || !villagers) return;
        Entities& horde = zombies->pool()->entities;

        if (input().pressed("ToggleWave")) {
            if (running) {
                removeAll(horde);
                villagers->reset();
                if (golems)   golems->reset();
                if (barriers) barriers->reset();
                running = false;
                wave    = 1;
                std::cout << "[Wave] everything is reset. Press space to start wave 1\n";
            } else {
                zombies->spawn(zombies->count + (wave - 1) * morePerWave);
                running = true;
                lost    = false;
                std::cout << "[Wave] wave " << wave << ": " << horde.count() << " zombies\n";
            }
            return;
        }

        if (!running || lost) return;
        if (villagers->pool()->entities.count() == 0) {
            lost = true;
            std::cout << "[Wave] all villagers are dead, you lost wave " << wave << ". Press space to reset\n";
        } else if (horde.count() == 0) {
            running = false;
            wave++;
            std::cout << "[Wave] you won! Press space to start wave " << wave << "\n";
        }
    }
};

REGISTER_COMPONENT(WaveManager, "WaveManager");
