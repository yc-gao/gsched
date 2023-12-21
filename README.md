# gsched

## deps

- gflags
- glog
- asio
- boost

## launch

```bash
export PATH="$PWD/build/install/bin:$PATH"
export LD_LIBRARY_PATH="$PWD/build/install/lib:$LD_LIBRARY_PATH"
export GLOG_logtostderr=1

cmake \
    -B build \
    -D CMAKE_EXPORT_COMPILE_COMMANDS=1 -DCMAKE_INSTALL_PREFIX=./build/install -DCMAKE_BUILD_TYPE=Debug \
    && cmake --build build -j 24 \
    && cmake --install build

rm -rf /tmp/gsched \
    && mkdir -p /tmp/gsched \
    && gsched_launcher --cfg examples/producer-consumer/app.json
```


