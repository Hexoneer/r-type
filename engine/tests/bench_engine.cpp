/*
** R-Type
** File description:
** bench_engine
*/

// Benchmark du Registry et de la boucle : ./bench_engine [nb_entites] [nb_frames]
// Budget d'une frame à 60 Hz : 16,67 ms.

#include "Engine.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>

class Pos : public IComponents {
public:
    float x = 0;
};

class Vel : public IComponents {
public:
    float dx = 1;
};

class Query : public ISystem {
public:
    void update(Registry& r, Clock::Duration) override { found = r.getEntitiesWith({typeid(Pos), typeid(Vel)}).size(); }
    size_t found = 0;
};

using Ms = std::chrono::duration<double, std::milli>;

template<class F>
static double timeMs(F&& f)
{
    auto t0 = std::chrono::steady_clock::now();
    f();
    return Ms(std::chrono::steady_clock::now() - t0).count();
}

int main(int argc, char** argv)
{
    const int entities = argc > 1 ? std::atoi(argv[1]) : 10000;
    const int frames = argc > 2 ? std::atoi(argv[2]) : 600;
    Engine e;

    double create = timeMs([&] {
        for (int i = 0; i < entities; ++i) {
            EntityHandle h = e.registry().createEntity();
            e.registry().addComponent(h, std::make_unique<Pos>());
            if (i % 2 == 0)
                e.registry().addComponent(h, std::make_unique<Vel>());
        }
    });
    auto& query = e.scheduler().add<Query>(Phase::Physics);

    const Clock::Duration step{1.0f / 60.0f};   // 1 frame = 1 tick de simulation
    double loop = timeMs([&] {
        for (int i = 0; i < frames; ++i)
            e.step(step);
    });

    double churn = timeMs([&] {   // création / destruction en continu
        for (int i = 0; i < entities; ++i)
            e.registry().destroyEntity(e.registry().createEntity());
    });

    std::printf("%d entites, %d frames\n", entities, frames);
    std::printf("creation            : %8.2f ms (%.3f us/entite)\n", create, create * 1000 / entities);
    std::printf("boucle              : %8.2f ms (%.3f ms/frame, budget 16.67 ms)\n", loop, loop / frames);
    std::printf("create+destroy      : %8.2f ms (%.3f us/entite)\n", churn, churn * 1000 / entities);
    std::printf("entites Pos+Vel     : %zu\n", query.found);
    return 0;
}
