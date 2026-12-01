FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build git gdb \
    clang clang-tools llvm libclang-rt-18-dev \
    cppcheck valgrind \
    python3 python3-pip curl ca-certificates \
 && rm -rf /var/lib/apt/lists/*
RUN pip3 install --break-system-packages gcovr
WORKDIR /work
CMD ["bash"]
