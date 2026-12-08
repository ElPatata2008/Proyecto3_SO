#pragma once
#include "mpi/Packets.hpp"
#include <optional>
#include <queue>

namespace cluster::master {
//Cola maestra que decide si el lote sigue y cuantos terminaron
class DynamicLoadBalancer {
public:
//recibe workchunck base con los datos y genera totalCunks lotes a partir de el
    explicit DynamicLoadBalancer(const mpi::WorkChunk& base);
    //entrega siguiente lote, devuelve nullptr cuando cola vacía
    std::optional<mpi::WorkChunk> next();
    void markDone();
    bool finished() const noexcept { return done_ == total_; }
    int  total()    const noexcept { return total_; }

private:
    std::queue<mpi::WorkChunk> pending_; //lotes pendientes (FIFO)
    int total_;
    int done_ = 0;
};

} // namespace cluster::master