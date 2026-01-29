source /home/developer/Ascend/cann/set_env.sh
rm -rf build
cmake -Bbuild && cmake --build build && ./build/bin/opapi_test