FROM ubuntu:22.04

RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends ca-certificates wget && \
    wget -O /etc/apt/trusted.gpg.d/llvm.asc https://apt.llvm.org/llvm-snapshot.gpg.key && \
    echo "deb https://apt.llvm.org/jammy/ llvm-toolchain-jammy-14 main" > /etc/apt/sources.list.d/llvm14.list && \
    apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      build-essential cmake git ca-certificates \
      python3 python3-venv \
      llvm-14-dev clang-14 libclang-rt-14-dev \
      zlib1g-dev libtinfo-dev \
      gdb && \
    rm -rf /var/lib/apt/lists/*

RUN ln -sf /usr/bin/clang-14 /usr/local/bin/clang && \
    ln -sf /usr/bin/clang++-14 /usr/local/bin/clang++ && \
    ln -sf /usr/bin/llvm-config-14 /usr/local/bin/llvm-config && \
    ln -sf /usr/bin/opt-14 /usr/local/bin/opt

ENV CC=clang-14 \
    CXX=clang++-14

WORKDIR /project
CMD ["/bin/bash"]
