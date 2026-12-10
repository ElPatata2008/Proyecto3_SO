# Instalación y configuración del entorno

Equipos conectados con Tailscale sobre WSL. Las IP son propias de cada red: si se
repite la instalación en otros equipos, reemplazar las de la tabla por las que
entregue `tailscale ip -4`. **pc-a** es el maestro (rank 0).
Si un paso no indica equipo, se hace en todos.

| Equipo | IP Tailscale | Rol final |
|---|---|---|
| pc-a | 100.69.191.1   | Maestro (rank 0) |
| pc-b | 100.102.249.46 | Trabajador (rank 1) |
| pc-c | 100.98.169.25  | Trabajador (rank 2) |
| pc-d | 100.77.245.0   | Colector (rank 3) |

## 1. Preparar WSL

Todos usan Ubuntu 26.04, para tener la misma versión de Open MPI. En PowerShell como administrador:

    wsl --install -d Ubuntu-26.04

En Ubuntu:

    sudo apt update
    sudo apt install openmpi-bin libopenmpi-dev openssh-server build-essential
    ompi_info | grep "Open MPI:"

La versión debe coincidir en todos (5.0.10).

**CUDA (opcional).** Solo hace falta en el equipo donde se compile con GPU:
controlador de NVIDIA en Windows y CUDA Toolkit en Ubuntu. Se comprueba con
`nvidia-smi` y `nvcc --version`. Sin `nvcc`, `./configure` avisa y el motor se
compila en CPU.

Crear el mismo usuario en todos:

    sudo adduser mpiuser
    sudo usermod -aG sudo mpiuser

Editar `/etc/wsl.conf` con `sudo nano /etc/wsl.conf`:

    [boot]
    systemd=true

    [user]
    default=mpiuser

    [network]
    generateHosts=false

Ejecutar `wsl --shutdown` en PowerShell y volver a abrir Ubuntu.

## 2. Tailscale (dentro de WSL)

    curl -fsSL https://tailscale.com/install.sh | sh
    sudo tailscale up --hostname pc-a    # pc-b, pc-c o pc-d según el equipo

Abrir el enlace que aparece y entrar a la red del grupo. Comprobar con `tailscale status` y `tailscale ip -4`.

## 3. Nombres y SSH

Agregar al final de `/etc/hosts` (`sudo nano /etc/hosts`) en **todos** los equipos:

    100.69.191.1 pc-a
    100.102.249.46 pc-b
    100.98.169.25 pc-c
    100.77.245.0 pc-d

Luego:

    sudo systemctl enable --now ssh
    ping -c 3 pc-b

## 4. SSH sin contraseña (solo pc-a)

    ssh-keygen -t ed25519          # Enter a todo, sin passphrase
    ssh-copy-id mpiuser@pc-a       # también a sí mismo
    ssh-copy-id mpiuser@pc-b
    ssh-copy-id mpiuser@pc-c
    ssh-copy-id mpiuser@pc-d
    ssh pc-b hostname              # no debe pedir contraseña

## 5. Decirle a MPI que use Tailscale

WSL tiene otra red (`eth0`) que no llega a los demás equipos.

    mkdir -p ~/.openmpi ~/.prte
    echo "btl_tcp_if_include = tailscale0" > ~/.openmpi/mca-params.conf
    echo "oob_tcp_if_include = tailscale0" > ~/.prte/mca-params.conf
    cat ~/.openmpi/mca-params.conf ~/.prte/mca-params.conf

## 6. Prueba básica

En **todos** los equipos:

    mkdir -p ~/mpi-prueba && cd ~/mpi-prueba

Crear el archivo MpiEnvironment.hpp:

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

Crear el archivo prueba.cpp:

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

Compilar en todos:

    mpicxx -std=c++17 prueba.cpp -o prueba

En pc-a, crear `~/mpi-prueba/hosts`:

    pc-a slots=1
    pc-b slots=1

Ejecutar desde pc-a:

    timeout 30 mpirun -np 2 --hostfile hosts hostname
    timeout 30 mpirun -np 2 --hostfile hosts ./prueba

## 7. Carpeta compartida con NFS

Todos ven `/opt/rendercluster`, que vive en pc-a.

En pc-a:

    sudo apt install nfs-kernel-server
    sudo mkdir -p /opt/rendercluster
    sudo chown mpiuser:mpiuser /opt/rendercluster
    id mpiuser                     # anotar uid y gid

Agregar a `/etc/exports`, reemplazando 1001 por el uid y gid anotados:

    /opt/rendercluster 100.64.0.0/10(rw,sync,no_subtree_check,all_squash,anonuid=1001,anongid=1001)

Activar:

    sudo systemctl enable --now nfs-kernel-server
    sudo exportfs -ra

En los demás equipos:

    sudo apt install nfs-common
    sudo mkdir -p /opt/rendercluster
    sudo mount -t nfs pc-a:/opt/rendercluster /opt/rendercluster

Para que se monte solo, agregar a `/etc/fstab`:

    pc-a:/opt/rendercluster /opt/rendercluster nfs _netdev,noauto,x-systemd.automount 0 0

Probar: `touch /opt/rendercluster/prueba.txt` en pc-b y verificar con `ls` en pc-a.

## 8. Compilar y probar el proyecto (desde pc-a)

Copiar el archivo entregado a la carpeta compartida y descomprimirlo (desde la carpeta donde se descargó):

    cp Proyecto3_Equipo1.tar.gz /opt/rendercluster/
    cd /opt/rendercluster
    tar -xzf Proyecto3_Equipo1.tar.gz
    cd Proyecto3_Equipo1-1.0

Compilar y probar en un solo equipo:

    ./configure
    make
    make check

`./configure` usa CUDA si encuentra `nvcc`; si no, compila el motor en CPU.
Para forzar la versión en CPU: `./configure --disable-cuda`.

Como la carpeta es compartida, el programa compilado lo ven los cuatro equipos
en la misma ruta. Si se compiló con CUDA, cada equipo necesita `libcudart.so`
en la ruta que indica `ldd` (normalmente `/usr/local/cuda/lib64`); si falta,
compilar con `--disable-cuda`.

## 9. Ejecutar el clúster (desde pc-a)

Revisar que `hostfile` liste los cuatro equipos con `slots=1`:

    pc-a slots=1
    pc-b slots=1
    pc-c slots=1
    pc-d slots=1

El orden define los roles: pc-a es el Maestro (rank 0), pc-b y pc-c los
Trabajadores (ranks 1 y 2) y pc-d el Colector (rank 3). Primero se comprueba
que MPI arranca en los cuatro:

    mpirun --hostfile hostfile -np 4 hostname

Luego se ejecuta el programa:

    mpirun --hostfile hostfile -np 4 ./render_cluster test/escenario_global.work

Debe terminar con el reporte consolidado y `Consistencia bitacora/reduccion : OK`.

Para ver las bibliotecas enlazadas:

    ldd render_cluster lib/libpipeline_engine.so

## 10. ThreadSanitizer

    make clean
    ./configure --enable-tsan --disable-cuda
    make check

ThreadSanitizer se ejecuta sobre el motor en CPU (con CUDA da fallas propias de
la combinación). Con esta opción el `Makefile` desactiva los componentes UCX de
Open MPI durante las pruebas, porque chocan con ThreadSanitizer al iniciar MPI.
Para volver al modo normal: `make clean && ./configure && make`.

## Problemas frecuentes

| Síntoma | Qué hacer |
|---|---|
| SSH: `Connection refused` | En ese equipo: `sudo systemctl enable --now ssh` |
| SSH: `Connection timed out` | Revisar `tailscale status` en ambos |
| `mpirun` se queda pegado | Revisar el paso 5 en todos los equipos |
| Aviso `invalid if_inexclude` | Borrar `~/.prte/mca-params.conf` en todos |
| `prted: command not found` (código 127) | Comparar versiones de Open MPI; deben ser iguales en todos |
| Desaparecen los nombres pc-a, pc-b | Revisar `generateHosts=false` |
| `couldn't open the help file` | Leer el error que aparece debajo |
| `libcudart.so... not found` | Instalar CUDA en ese equipo o compilar con `--disable-cuda` |
| La carpeta `/opt/rendercluster` aparece vacía | Montarla de nuevo (paso 7); pc-a debe estar encendido |