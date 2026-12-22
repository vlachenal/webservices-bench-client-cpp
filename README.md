# webservices-bench-client-cpp

C++ implementation of [webservices-bench-client](https://github.com/vlachenal/webservices-bench-client) with
[AnCH framework](https://github.com/vlachenal/anch-framework): it runs test suites against a
[webservices-bench](https://github.com/vlachenal/webservices-bench) server (Java or
[C++](https://github.com/vlachenal/webservices-bench-cpp) implementation).

## Test suite

As the Java client, a test suite:
1. deletes every customers ;
2. creates the customers of the data set ;
3. lists every customers (one call for each customer of the data set) ;
4. gets every customer details ;
5. sends client call statistics to the server (consolidated with server statistics in database), purges server
   statistics and deletes every customers.

Each step adds one call for each customer in a thread pool (`anch::ThreadPool`) of `NB_CALLS` threads which is
started once every calls have been added. Each thread uses its own connection (`anch::ResourcePool` of `NB_CALLS`
`anch::rest::Client` with a curl transport, without proxy: curl does not read proxy environment variables at each
request). Calls are timed with `std::chrono::steady_clock` nanoseconds, as Java `System.nanoTime()` and servers.

Thrift code is generated with the `templates` option: the customer and statistics clients are instantiated on the
protocol that `anch::rest::thriftClientProtocol` creates on the HTTP transport
(`anch::codec::ThriftConcreteProtocol<COMPACT, anch::rest::ThriftTransport>`) and call it without virtual call per
value.

The client keeps the memory it frees, as the JVM heap of the Java client (glibc `mallopt` at startup: no heap
trimming below 64 MiB, no `mmap` below 32 MiB): otherwise list calls give their large temporaries (vector of 1001
customers up to 311 KB) back to the system and the next call faults their pages again.

| Protocol                | Customer service                                             | Statistics service        |
|-------------------------|--------------------------------------------------------------|---------------------------|
| `rest` (JSON)           | `GET/POST/DELETE /rest/customer`, `GET /rest/customer/{id}` | `PUT/DELETE /rest/stats`  |
| `protobuf` (REST)       | `GET/POST/DELETE /protobuf/customer`, `GET /protobuf/customer/{id}` | `PUT/DELETE /protobuf/stats` |
| `thrift` (HTTP)         | `POST /thrift/customer`                                     | `POST /thrift/statistics` |

Differences with the Java client:
- no SOAP and no WebFlux client ;
- Thrift messages use the compact protocol, as the Java client, with the
  `application/vnd.apache.thrift.compact` content type ;
- client runtime in test suites is the compiler (`jvm`) and `AnCH Framework` (`vendor`) ;
- the details of a customer whose creation has failed are not requested (the call is recorded as failed) ;
- data set ZIP codes are strings (numbers in Java client data set).

As the Java client, HTTP compression is only stored in the test suite.

## Layout

| Path                              | Content                                                                    |
|-----------------------------------|----------------------------------------------------------------------------|
| `inc/wsbench/client/dto.hpp`      | data set and RESTful API objects and their `anch::Mapping` description (JSON) |
| `inc/wsbench/client/testSuite.hpp`| test suite runner (thread pool, connections pool, calls statistics)        |
| `inc/wsbench/client`, `src/wsbench/client` | settings, data set and protocol test suites                        |
| `src/main.cpp`                    | command line                                                               |
| `thrift/`, `protobuf/`            | IDL of webservices-bench (code generated at build time)                    |
| `conf/wsbench-client.ini`         | configuration (server, data set, hardware, logs)                           |
| `data/data_set.json`              | data set (1001 customers, from the Java client)                            |
| `launch.sh`                       | run test suites for several protocols, mappers and numbers of simultaneous calls |
| `test/`                           | unit tests (anch-ut): every protocol against a mock server (`anch::rest::Api`) |

## Build

Prerequisites: GCC 13+ or Clang, CMake 3.25+, Thrift (compiler and library), Boost headers, Protobuf, libcurl and
AnCH framework installed with REST client (curl, Thrift, Protocol Buffers) support. The version after 0.4.0
(`master`, since [anch-framework#86](https://github.com/vlachenal/anch-framework/pull/86)) is required:
`anch::rest::thriftClientProtocol` creates the Thrift protocol on the HTTP transport:

```sh
# AnCH framework
cmake -S anch-framework -B anch-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DANCH_BUILD_TESTS=OFF -DCMAKE_INSTALL_PREFIX=$HOME/anch
cmake --build anch-build && cmake --install anch-build

# webservices-bench-client-cpp
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=$HOME/anch
cmake --build build
ctest --test-dir build
```

Unit tests need `anch::ut` and `anch::rest-server` (`-DWSBENCH_CLIENT_BUILD_TESTS=OFF` to skip them).

## Usage

The build directory contains the executable, its configuration and the data set:

```sh
cd build
./wsbench-client-cpp [OPTIONS] PROTOCOL NB_CALLS
```

- `PROTOCOL`: `rest`, `thrift` or `protobuf` ;
- `NB_CALLS`: number of simultaneous calls ;
- `-m`, `--mapper MAPPER`: server mapper, `manual` (default), `dozer` or `mapstruct` ;
- `-z`, `--compression COMPRESSION`: HTTP compression stored in the test suite (`none` or `null` for none) ;
- `-c`, `--comment COMMENT`: test suite comment ;
- `-f`, `--conf-dir DIR`: folder of `wsbench-client.ini` (default: current directory).

`wsbench-client.ini` sets the server (`WSBENCH_HOST`, `WSBENCH_PORT` environment variables, `localhost:8080` by
default, `base-url` for a server path as `/webservices-bench`), the data set (`WSBENCH_DATASET`), the client
hardware stored in test suites (`WSBENCH_CPU`, `WSBENCH_MEMORY`), HTTP timeouts and logs (AnCH logger).

To launch test suites, `launch.sh` runs the client for each protocol, each mapper and from 1 to `CALLS`
simultaneous calls:

```sh
./launch.sh -n 8 -P rest,thrift,protobuf -M manual -c "My comment"
```

Options: `-p`, `--path` (client executable, default: next to the script then from `PATH`), `-f`, `--conf-dir`,
`-n`, `--nb-calls`, `-z`, `--compression`, `-c`, `--comment`, `-P`, `--protocols` (default:
`rest,thrift,protobuf`), `-M`, `--mappers` (default: `manual,dozer,mapstruct`) and `-h`, `--help`.

## Results

The comparison with the Java implementation on PostgreSQL (throughput, call durations, CPU and memory of servers,
clients and PostgreSQL) is published in webservices-bench:
[results-java-vs-cpp.md](https://github.com/vlachenal/webservices-bench/blob/master/results-java-vs-cpp.md).

On the desktop (AMD Ryzen 7 7800X3D), with AnCH after its performance work, from 1 to 64 simultaneous calls
([details](https://github.com/vlachenal/webservices-bench/blob/master/results-java-vs-cpp-desktop-full.md)), this
client uses 86 to 250 ms of CPU per 1000 calls, against 436 to 1 476 ms for the Java client, and up to 48 MB of
memory, against 344 to 564 MB. With the C++ server, the stack handles 17 800 to 18 500 calls/s in REST from 16
simultaneous calls, ×2.5 to ×2.6 the Java stack.

## License

[WTFPL](COPYING).
