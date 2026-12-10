
#include "engine/BoundedBuffer.hpp"

#include <iostream>
#include <cassert>
#include <thread>
#include <optional>

using namespace pipeline::engine;

int main() {

    std::cout << "Pruebas BoundedBuffer\n";

    {
        BoundedBuffer<int> buffer(3);

        assert(buffer.push(10));
        assert(buffer.push(20));

        assert(buffer.pop() == 10);
        assert(buffer.pop() == 20);

        std::cout << "Prueba 1: FIFO correcta\n";
    }

    {
        BoundedBuffer<int> buffer(2);

        assert(buffer.push(10));
        assert(buffer.push(20));

        assert(buffer.size() == 2);

        std::cout << "Prueba 2: Capacidad correcta\n";
    }

    {
        BoundedBuffer<int> buffer(2);

        buffer.push(10);
        buffer.close();

        assert(buffer.pop() == 10);
        assert(!buffer.pop().has_value());

        assert(!buffer.push(20));

        std::cout << "Prueba 3: Cierre correcto\n";
    }

    {
        BoundedBuffer<int> buffer(2);

        buffer.push(10);
        buffer.abort();

        assert(buffer.empty());
        assert(!buffer.pop().has_value());
        assert(!buffer.push(20));

        std::cout << "Prueba 4: Aborto correcto\n";
    }
    {
        BoundedBuffer<int> buffer(1);

        std::thread productor([&]() {
            buffer.push(100);
        });

        std::thread consumidor([&]() {
            auto elemento = buffer.pop();
            assert(elemento == 100);
        });

        productor.join();
        consumidor.join();

        std::cout << "Prueba 5: Concurrencia correcta\n";
    }

    std::cout << "\nTodas las pruebas finalizaron.\n";

    return 0;
}
