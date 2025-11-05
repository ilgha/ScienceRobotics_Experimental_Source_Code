# Poca simu
mkdir build
cd build
cmake -DCMAKE_INSTALL_PREFIX=$ARGOS_INSTALL_PATH/argos3-dist ..
make 
make install

# Poca real
mkdir epuck_build
cd epuck_build
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=/home/trackingsystem/Ilyes/Epuck-POCA-Argos/argos-poca/src/cmake/TargetEPuck.cmake -DCMAKE_MAKE_PROGRAM=/usr/bin/make ..
make