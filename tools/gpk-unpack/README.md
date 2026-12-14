# GPK 解包工具 (gpk-unpack)

在 amd64 主机上解包 / 校验 R36S 掌机使用的 `.gpk` 游戏包。工具本体是 aarch64 二进制，通过 qemu-user 运行；因它依赖 GLIBC 2.39，镜像会从 tuna 镜像下载 noble (24.04) 的 arm64 运行时库作为 sysroot 供 `qemu -L` 使用。

## 构建 / Build

```sh
docker build -t gpk-unpack:latest .
```

基础镜像 `r36s-wordpet-cross:latest` 是本地已有的 Ubuntu 22.04（含 arm64 架构与 tuna 源），避免缓慢的仓库拉取。构建出的 `gpk-unpack` / `gpk-verify` 二进制不入库。

## 使用 / Usage

```sh
# 单个文件
docker run --rm -v <gpk目录>:/gpk -v <输出目录>:/out gpk-unpack:latest \
  --input /gpk/龙珠Z.gpk --output /out/龙珠Z

# 批量（目录内全部 *.gpk）
docker run --rm -v <gpk目录>:/gpk -v <输出目录>:/out gpk-unpack:latest /gpk /out

# 批量（指定名称）
docker run --rm -v <gpk目录>:/gpk -v <输出目录>:/out gpk-unpack:latest /gpk /out 龙珠Z 极品飞车
```

`entrypoint.sh` 会先在容器内的暂存目录解包，再复制到目标目录（gpk-unpack 只能安装到 `/roms/ports` 一级目录下）。
