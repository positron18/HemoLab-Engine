ARG BASE=debian:bookworm
FROM $BASE AS build
ARG BASE
ARG PKG=debian

RUN echo "Building against base: ${BASE} using the ${PKG} package manager"

ENV TERM linux

# Switch to root to perform admin tasks
USER root

RUN if [ "$PKG" = "debian" ]; then \
  apt-get update && \
  apt-get -y install ca-certificates wget gpg && \
  apt-get -y install lsb-release software-properties-common gnupg && \
  apt-get -y install git wget build-essential java-common python3-pip python3-venv && \
  wget -qO- https://apt.llvm.org/llvm.sh | sudo bash -s -- 22 && \
  update-alternatives --install /usr/bin/clang clang /usr/bin/clang-22 200 && \
  update-alternatives --install /usr/bin/clang++ clang++ /usr/bin/clang++-22 200 && \
  wget -O - https://apt.corretto.aws/corretto.key | gpg --dearmor -o /usr/share/keyrings/corretto-keyring.gpg && \
  echo "deb [signed-by=/usr/share/keyrings/corretto-keyring.gpg] https://apt.corretto.aws stable main" | tee /etc/apt/sources.list.d/corretto.list && \
  apt-get update && \
  apt-get -y install java-1.8.0-amazon-corretto-jdk && \
  wget https://github.com/Kitware/CMake/releases/download/v4.3.1/cmake-4.3.1-linux-x86_64.sh && \
  sh cmake-4.3.1-linux-x86_64.sh --prefix=/usr/local --exclude-subdir && \
  rm cmake-4.3.1-linux-x86_64.sh && \
  rm -rf /var/lib/apt/lists/* \
  ;fi
RUN if [ "$PKG" = "fedora" ]; then \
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
    mkdir /pulse && \
    mkdir /build && \
    cd /build  && \
    cmake -DCMAKE_INSTALL_PREFIX=/pulse \
          -DCMAKE_BUILD_TYPE:STRING=Release \
          -DCMAKE_C_COMPILER=clang \
          -DCMAKE_CXX_COMPILER=clang++ \
          /source && \
    make -j4 && \
    cd /source  && \
    pip install -r requirements.txt && \
    cd $HOME && \
    rm -rf /build && \
    rm -rf /source

ENV PYTHONPATH="${PYTHONPATH}:/pulse/bin:/pulse/python"

# Switch back to a non-root user for security
USER 1000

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
      
# Deploy into a scratch container
# Intended use:
# Create container
#   docker create --name pulse_install pulse_scratch
# Copy files out
#   docker cp pulse_install:/pulse .
# Delete container
#   docker rm pulse_install
FROM scratch
COPY --from=build /pulse/ /pulse
ENTRYPOINT ["/pulse"]
