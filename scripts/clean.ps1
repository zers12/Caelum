[CmdletBinding()]
param(
    [switch]$BuildOnly,
    [switch]$ArtifactsOnly,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot

$targets = @()
if ($BuildOnly -and -not $ArtifactsOnly) {
    $targets += "_build"
} elseif ($ArtifactsOnly -and -not $BuildOnly) {
    $targets += "_artifacts"
} else {
    $targets += "_build", "_artifacts"
}

foreach ($rel in $targets) {
    $fullPath = Join-Path $RepoRoot $rel
    if (Test-Path $fullPath) {
        if ($DryRun) {
            Write-Host "[DryRun] Would remove: $fullPath"
        } else {
            Write-Host "Removing: $fullPath"
            Remove-Item -LiteralPath $fullPath -Recurse -Force
        }
    } else {
        Write-Host "Skip (not found): $fullPath"
    }
}
