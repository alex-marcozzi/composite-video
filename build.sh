echo "Building project..."
mkdir -p build
cd build
cmake -DPICO_BOARD=pico2 ..
make -j$(nproc)
cd ..
echo "Done."