# Gathers objective facts for a code-report: commit, local changes, files and line counts,
# recent history and existing reports. Run from the repo root.
#   powershell -NoProfile -ExecutionPolicy Bypass -File .claude/skills/code-report/gather.ps1 -Area ScriptEngine -Paths Stimpi/Stimpi/src/Stimpi/Scripting
param(
    [Parameter(Mandatory = $true)][string]$Area,
    [Parameter(Mandatory = $true)][string[]]$Paths,
    [int]$LogCount = 15
)

$ErrorActionPreference = 'Stop'
$root = (git rev-parse --show-toplevel).Trim()
Set-Location $root

$sourceExt = @('.h', '.hpp', '.cpp', '.c', '.cs', '.lua', '.glsl', '.vert', '.frag', '.shader', '.inl')

Write-Output "## Report facts: $Area"
Write-Output ""
Write-Output ("Date:    " + (Get-Date -Format 'yyyy-MM-dd'))
Write-Output ("Branch:  " + (git rev-parse --abbrev-ref HEAD).Trim())
Write-Output ("Commit:  " + (git log -1 --format='%h %s').Trim())
Write-Output ""

# Validate paths (-File passes "a,b" as one string, so split it)
$Paths = $Paths | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }
$valid = @()
foreach ($p in $Paths) {
    if (Test-Path $p) { $valid += $p } else { Write-Output "WARNING: path not found: $p" }
}
if ($valid.Count -eq 0) { Write-Output "No valid paths."; exit 1 }

# Local changes in scope (ignore editor-churn files)
Write-Output "### Local changes in scope"
$status = git status --porcelain -- $valid | Where-Object { $_ -notmatch 'imgui\.ini$|\.d2s$|\.fab$' }
if ($status) { $status | ForEach-Object { Write-Output "  $_" } } else { Write-Output "  none" }
Write-Output ""

# Files and line counts
Write-Output "### Files"
$files = foreach ($p in $valid) {
    $item = Get-Item $p
    if ($item.PSIsContainer) {
        Get-ChildItem $p -Recurse -File | Where-Object {
            $sourceExt -contains $_.Extension.ToLower() -and $_.FullName -notmatch '\\(bin|bin-int|obj|vendor)\\'
        }
    } else { $item }
}
$total = 0
$rows = foreach ($f in ($files | Sort-Object FullName -Unique)) {
    # ReadAllLines counts blank lines too (Measure-Object -Line skips them), matching wc -l and editor line numbers
    $lines = [System.IO.File]::ReadAllLines($f.FullName).Length
    $total += $lines
    $rel = $f.FullName.Substring($root.Length + 1).Replace('\', '/')
    "{0,6}  {1}" -f $lines, $rel
}
$rows | ForEach-Object { Write-Output $_ }
Write-Output ("{0,6}  TOTAL ({1} files)" -f $total, @($rows).Count)
Write-Output ""

# Recent history
Write-Output "### Recent commits touching scope (last $LogCount)"
git log -n $LogCount --format='  %h %ad %s' --date=short -- $valid | ForEach-Object { Write-Output $_ }
Write-Output ""

# Existing reports
Write-Output "### Existing reports"
$docs = Get-ChildItem 'Stimpi/Docs' -Filter "$Area*" -File -ErrorAction SilentlyContinue
if ($docs) {
    foreach ($d in $docs) {
        $last = (git log -1 --format='%h %ad' --date=short -- $d.FullName 2>$null)
        if (-not $last) { $last = 'not committed' }
        Write-Output ("  Stimpi/Docs/{0}  (last commit: {1})" -f $d.Name, $last)
    }
} else { Write-Output "  none" }
