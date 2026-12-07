# Vamos a usar Hamachi para esto, así que necesitamos instalarlo cada uno y unirse a la red:

    https://www.vpn.net
    - ID de red : cluster-mpi
    - contraseña: so123

    IPv4 de cada uno
    - 25.15.107.50 [yo]
    - 25.18.81.222 [roci]
    - 
    - 

# Hamachi tiene que estar instalado en Windows, y hay que hacer que WSL use la misma red que Windwos:

    - crea o editar el archivo C:\Users\[usuario]\.wslconfig
    - Escribir esto dentro del archivo:
        [wsl2]
        networkingMode=mirrored
    TIENE QUE QUEDAR CON EL NOMBRE ".wslconfig"
    - Usar esto en PowerShell:
        $ Set-NetFirewallHyperVVMSetting -Name '{40E0AC32-46A5-438A-A0B2-2B479E8F2E90}' -DefaultInboundAction Allow
        $ wsl --shutdown  
    - Usar este comando en WSL para comprobar que funcione
        $ ip addr | grep "25\."


# Instalar MPI en WSL:

    $ sudo apt update
    $ sudo apt install openmpi-bin libopenmpi-dev openssh-server build-essential -y

    Para confirmar la versión instalada y si el Host es el de Windows:
    $ ompi_info | grep "Open MPI:"
    $ mpirun -np 2 hostname

# Crear usuario en WSL. Es importante que todos tengamos un usuario con el mismo nombre.

    Usen una contraseña simple para el nuevo usuario, será facilitará unas cosas más adelante, podemos coorindar una contraseña para todos:
    $ sudo adduser mpiuser
    $ sudo usermod -aG sudo mpiuser

    Para cambiar de usuario. IMPORTANTE MANTENERSE CON ESE USUARIO DESDE AHORA:
    $ su - mpiuser

# Configuración

    $ sudo nano /etc/hosts
    Escribir esto al final y guardan (Ctrl+O > Enter > Ctrl+X). Después se ponen sus IPv4 como en la parte de arriba:
        25.15.107.50 pc-a
        25.18.81.222 pc-b
        25.x.x.x pc-c
        25.x.x.x pc-d

    Hay que encender el servidor SSH cada vez que se abra WSL:
    $ sudo service ssh start

# Conectar SSH sin contraseña (Sólo pc-a)

    Acá es donde se crea una llave para que todos puedan conectarse.

    Crear llave:
    $ ssh-keygen -t ed25519
    Enter > DEJAR SIN PASSPHRASE > Enter

    Copiar la llave pública del resto:
    $ ssh-copy-id mpiuser@pc-b
    yes > contraseña del equipo.

    Intentar entrar al otro equipo:
    $ ssh pc-b
    $ exit

    Si este comando muestra el nombre del equipo sin preguntar, es porque todo funciona bien:
    $ ssh pc-b hostname

# PRUEBA
    Acá conviene que se cree la carpeta en WSL, ya que debemos de tener todo en la misma ubicación.

    Creen una carpeta nueva para esto:
    $ mkdir -p ~/mpi-prueba && cd ~/mpi-prueba
    $ nano MpiEnvironment.hpp
    Pegar esto dentro y guardar:
        #pragma once
        #include <mpi.h>

        class MpiEnvironment {
        public:
            MpiEnvironment(int& argc, char**& argv) {
                MPI_Init_thread(&argc, &argv, MPI_THREAD_MULTIPLE, &provided_);
                MPI_Comm_rank(MPI_COMM_WORLD, &rank_);
                MPI_Comm_size(MPI_COMM_WORLD, &size_);
            }
            ~MpiEnvironment() { MPI_Finalize(); }

            MpiEnvironment(const MpiEnvironment&) = delete;
            MpiEnvironment& operator=(const MpiEnvironment&) = delete;

            int rank() const { return rank_; }
            int size() const { return size_; }
            bool multithreadOk() const { return provided_ >= MPI_THREAD_MULTIPLE; }

        private:
            int provided_ = 0, rank_ = 0, size_ = 0;
        };
    $ nano prueba.cpp
    Pegar esto dentro y guardar:
        #include "MpiEnvironment.hpp"
        #include <cstdio>
        #include <cstring>
        #include <unistd.h>

        int main(int argc, char** argv) {
            MpiEnvironment env(argc, argv);

            char host[64];
            gethostname(host, sizeof host);
            printf("[Rank %d de %d] corriendo en %s | multihilo: %s\n",
                env.rank(), env.size(), host, env.multithreadOk() ? "SI" : "NO");

            const int TAG = 99;
            char msg[100];

            if (env.rank() == 0) {
                strcpy(msg, "Hola desde el Maestro!");
                MPI_Send(msg, 100, MPI_CHAR, 1, TAG, MPI_COMM_WORLD);
                MPI_Recv(msg, 100, MPI_CHAR, 1, TAG, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                printf("[Rank 0] Respuesta recibida: \"%s\"\n", msg);
            } else if (env.rank() == 1) {
                MPI_Recv(msg, 100, MPI_CHAR, 0, TAG, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                printf("[Rank 1] Recibi: \"%s\"\n", msg);
                strcpy(msg, "Recibido fuerte y claro!");
                MPI_Send(msg, 100, MPI_CHAR, 0, TAG, MPI_COMM_WORLD);
            }
            return 0;
        }
    $ mpicxx -std=c++17 prueba.cpp -o prueba

    En la misma carpeta (~/mpi-prueba):
    $ nano hosts
    Pegar esto y guardar:
        pc-a slots=1
        pc-b slots=1
    
    $ cd ~/mpi-prueba 
    Por ahora somos 2, pero cuando seamos todos se cambia "-np 4":
    $ mpirun -np 2 --hostfile hosts \
        --mca btl_tcp_if_include 25.0.0.0/8 \
        --mca oob_tcp_if_include 25.0.0.0/8 \
        ./prueba
