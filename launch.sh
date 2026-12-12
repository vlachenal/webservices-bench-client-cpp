#!/bin/bash
# Copyright © 2017 Vincent Lachenal
# This work is free. You can redistribute it and/or modify it under the
# terms of the Do What The Fuck You Want To Public License, Version 2,
# as published by Sam Hocevar. See the COPYING file for more details.

script_name=$0

printHelp() {
    cat <<EOF2
usage: $script_name [OPTIONS]
OPTIONS:
  -p, --path		PATH		the client executable path (default: wsbench-client-cpp next to this script, then from PATH)
  -f, --conf-dir	DIR		the folder of wsbench-client.ini (default: current directory)
  -n, --nb-calls	CALLS		the maximum number of simultaneous calls: it will execute from 1 to CALLS runs (default: 1)
  -z, --compression	COMPRESSION	HTTP compression (optional)
  -c, --comment		COMMENT		the test suite comment (optional)
  -P, --protocols	PROTOCOLS	comma separated protocols to test among rest, thrift and protobuf
					(default: rest,thrift,protobuf)
  -M, --mappers		MAPPERS		comma separated server mappers among manual, dozer and mapstruct
					(default: manual,dozer,mapstruct)
EOF2
}

fail() {
    echo "$1"
    printHelp
    exit 1
}

# Parse command line arguments +
client_path=""
conf_dir="."
nb_calls=1
compression="none"
comment=""
protocols="rest,thrift,protobuf"
mappers="manual,dozer,mapstruct"
while [[ $# -gt 0 ]]; do
    key="$1"
    case $key in
	-p|--path)
	    shift
	    client_path="$1"
	    [[ "${client_path}" = "" ]] && fail "No value for PATH"
	    ;;
	-f|--conf-dir)
	    shift
	    conf_dir="$1"
	    [[ "${conf_dir}" = "" ]] && fail "No value for DIR"
	    ;;
	-n|--nb-calls)
	    shift
	    nb_calls="$1"
	    [[ "${nb_calls}" =~ ^[1-9][0-9]*$ ]] || fail "Invalid number of calls: $1"
	    ;;
	-z|--compression)
	    shift
	    compression="$1"
	    [[ "${compression}" = "" ]] && fail "No value for COMPRESSION"
	    ;;
	-c|--comment)
	    shift
	    comment="$1"
	    [[ "${comment}" = "" ]] && fail "No value for COMMENT"
	    ;;
	-P|--protocols)
	    shift
	    protocols="$1"
	    [[ "${protocols}" = "" ]] && fail "No value for PROTOCOLS"
	    ;;
	-M|--mappers)
	    shift
	    mappers="$1"
	    [[ "${mappers}" = "" ]] && fail "No value for MAPPERS"
	    ;;
	-h|--help)
	    printHelp
	    exit 0
	    ;;
	*)
	    fail "Unknow option $key"
	    ;;
    esac
    shift
done

IFS=',' read -ra PROTOS <<< "${protocols}"
for proto in "${PROTOS[@]}"; do
    case $proto in
	rest|thrift|protobuf)
	    ;;
	*)
	    fail "Unknown protocol: ${proto}"
	    ;;
    esac
done
IFS=',' read -ra MAPPERS <<< "${mappers}"
for mapper in "${MAPPERS[@]}"; do
    case $mapper in
	manual|dozer|mapstruct)
	    ;;
	*)
	    fail "Unknown mapper: ${mapper}"
	    ;;
    esac
done
# Parse command line arguments -

# Retrieve client executable +
if [[ "${client_path}" = "" ]]; then
    script_dir=$(dirname "$(readlink -f "$0")")
    if [[ -x "${script_dir}/wsbench-client-cpp" ]]; then
	client_path="${script_dir}/wsbench-client-cpp"
    else
	client_path=$(command -v wsbench-client-cpp)
    fi
fi
if [[ "${client_path}" = "" || ! -x "${client_path}" ]]; then
    echo "No wsbench-client-cpp executable has been found"
    exit 1
fi
# Retrieve client executable -

for proto in "${PROTOS[@]}"; do
    for mapper in "${MAPPERS[@]}"; do
	for((i=1;i<=nb_calls;i++)); do
	    echo "Run test suite for ${proto} (${mapper} mapper) with $i simultaneous calls"
	    args=(-f "${conf_dir}" -z "${compression}" -m "${mapper}")
	    if [[ "${comment}" != "" ]]; then
		args+=(-c "${comment}")
	    fi
	    "${client_path}" "${args[@]}" "${proto}" "$i" || exit $?
	done
    done
done

exit 0
