# Builds KaiJam.nro with the kaijam-devkit Docker image (docker/Dockerfile).
#   .\build.ps1           build the .nro
#   .\build.ps1 test      run the host tests with coverage, and the threads' with TSan
#   .\build.ps1 preview   render UI screenshots to tests\preview\build and check every touch target
#   .\build.ps1 clean     remove build output
param([ValidateSet('nro', 'test', 'preview', 'clean')][string]$Target = 'nro')

$ErrorActionPreference = 'Stop'
$project = $PSScriptRoot
$image = 'kaijam-devkit'
$limits = '-m', '2g', '--memory-swap', '2g', '--cpus', '3'

docker image inspect $image *> $null
if ($LASTEXITCODE -ne 0) {
    throw "Docker image '$image' not found. Build it with: docker build -t $image docker (after the ounce-devkit image)"
}

$mount = "${project}:/build/kaijam"
switch ($Target) {
    'nro'     { docker run --rm @limits -v $mount -w /build/kaijam $image sh -c 'sh third_party/verify.sh >/dev/null && make -j3' }
    'test'    { docker run --rm @limits --security-opt seccomp=unconfined -v $mount -w /build/kaijam/tests $image timeout 900 make coverage tsan }
    'preview' { docker run --rm @limits --security-opt seccomp=unconfined -v $mount -w /build/kaijam/tests/preview $image timeout 300 make }
    'clean'   { docker run --rm @limits -v $mount -w /build/kaijam $image sh -c 'make clean && make -C tests clean && make -C tests/preview clean' }
}
if ($LASTEXITCODE -ne 0) { throw "Build failed (exit code $LASTEXITCODE)." }
