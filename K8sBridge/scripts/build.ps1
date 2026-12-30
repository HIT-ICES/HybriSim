param(
    [ValidateSet('windows', 'linux')]
    [string]$Target = 'linux',
    [ValidateSet('amd64')]
    [string]$Arch = 'amd64'
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Output = Join-Path $Root "bin/$Target-$Arch"
New-Item -ItemType Directory -Force $Output | Out-Null

$oldGoos = $env:GOOS
$oldGoarch = $env:GOARCH
$oldCgo = $env:CGO_ENABLED
try {
    Push-Location $Root
    $env:CGO_ENABLED = '0'

    $env:GOOS = $Target
    $env:GOARCH = $Arch
    $suffix = if ($Target -eq 'windows') { '.exe' } else { '' }
    go build -trimpath -ldflags '-s -w' -o "$Output/hybrisim-k8s-bridge$suffix" ./cmd/hybrisim-k8s-bridge
    if ($LASTEXITCODE -ne 0) { throw 'go build failed' }
}
finally {
    Pop-Location
    $env:GOOS = $oldGoos
    $env:GOARCH = $oldGoarch
    $env:CGO_ENABLED = $oldCgo
}
