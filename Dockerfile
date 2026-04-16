ARG BASE=debian:bookworm
FROM $BASE
ARG BASE

RUN echo $BASE

ENV TERM linux


RUN if [ "$BASE" = "debian:bookworm" ]; then \
  apt-get update && \
  apt-get -y install ca-certificates wget gpg && \ 
  apt-get -y install git wget build-essential java-common python3-pip python3-venv && \
  apt-get -y install clang-format clang-tidy clang-tools clang clangd libc++-dev libc++1 libc++abi-dev libc++abi1 libclang-dev && \
  apt-get -y install libclang1 liblldb-dev libllvm-ocaml-dev libomp-dev libomp5 lld lldb llvm-dev llvm-runtime llvm python3-clang && \
  wget -O - https://apt.corretto.aws/corretto.key | gpg --dearmor -o /usr/share/keyrings/corretto-keyring.gpg && \
  echo "deb [signed-by=/usr/share/keyrings/corretto-keyring.gpg] https://apt.corretto.aws stable main" | tee /etc/apt/sources.list.d/corretto.list && \
  apt-get update && \
  apt-get -y install java-1.8.0-amazon-corretto-jdk && \
  wget https://github.com/Kitware/CMake/releases/download/v4.3.1/cmake-4.3.1-linux-x86_64.sh && \
  sh cmake-4.3.1-linux-x86_64.sh --prefix=/usr/local --exclude-subdir \
  ;fi
RUN if [ "$BASE" = "fedora:32" ]; then \
  dnf check-update && \
  dnf -y install git make gcc gcc-c++ cmake python3-devel python3-pip && \
  rpm --import https://yum.corretto.aws/corretto.key && \
  curl -L -o /etc/yum.repos.d/corretto.repo https://yum.corretto.aws/corretto.repo && \
  yum install -y java-1.8.0-amazon-corretto-devel \
  ;fi
  
# Setup a virtual environment for python
RUN python3 -m venv /opt/venv
ENV PATH="/opt/venv/bin:$PATH"
 
# Pull in local source and build
COPY . /source
RUN export JAVA_HOME=/usr/lib/jvm/java-1.8.0-amazon-corretto && \
    mkdir build && \
    mkdir pulse && \
    cd /build  && \
    cmake -DCMAKE_INSTALL_PREFIX=/pulse \
          -DCMAKE_BUILD_TYPE:STRING=Release \
          -DCMAKE_C_COMPILER=clang \
          -DCMAKE_CXX_COMPILER=clang++ \
          -DCMAKE_CXX_FLAGS=-stdlib=libc++ \
          /source && \
    cd /build && \
    make -j4 && \
    cd /  && \
    rm -rf /build


ENV PYTHONPATH /pulse/bin:/pulse/python

# Build-time metadata as defined at http://label-schema.org
ARG BUILD_DATE
ARG IMAGE=pulse
ARG VERSION=latest
ARG VCS_REF
ARG VCS_URL
LABEL org.label-schema.build-date=$BUILD_DATE \
      org.label-schema.name=$IMAGE \
      org.label-schema.version=$VERSION \
      org.label-schema.vcs-ref=$VCS_REF \
      org.label-schema.vcs-url=$VCS_URL \
      org.label-schema.schema-version="1.0"

CMD [ "bash" ]
