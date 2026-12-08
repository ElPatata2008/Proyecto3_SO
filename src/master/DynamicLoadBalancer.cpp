#include "master/DynamicLoadBalancer.hpp"
#include <stdexcept>

namespace cluster::master {

DynamicLoadBalancer::DynamicLoadBalancer(const mpi::WorkChunk& base)
    : total_(base.totalChunks) {
    //se rechaza un escenario sin lotes
    if (total_ <= 0) {
        throw std::invalid_argument("DynamicLoadBalancer: totalChunks debe ser > 0");
    }
    //Llena la cola con total_loites. Todos copian datos base y cambia el chunkId
    for (int id = 0; id < total_; ++id) {
        mpi::WorkChunk chunk = base;
        chunk.chunkId = id;
        pending_.push(chunk);
    }
}

std::optional<mpi::WorkChunk> DynamicLoadBalancer::next() {
    //sin lotes pendientes el maestro manda TAG_STOP
    if (pending_.empty()) {
        return std::nullopt;
    }
    //saca el primero de la cola (FIFO) y lo entrega
    mpi::WorkChunk chunk = pending_.front();
    pending_.pop();
    return chunk;
}

void DynamicLoadBalancer::markDone() {
    if (done_ < total_) {
        ++done_;
    }
}

} // namespace cluster::master