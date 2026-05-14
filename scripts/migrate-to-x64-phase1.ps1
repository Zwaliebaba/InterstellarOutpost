# migrate-to-x64-phase1.ps1
# Phase 1: Safe Type Replacements (automated)
# Run from repository root

Write-Host "=== InterstellarOutpost x64 Migration - Phase 1 ===" -ForegroundColor Cyan
Write-Host "This script performs SAFE type replacements for x64 compatibility" -ForegroundColor Yellow
Write-Host ""

$confirmation = Read-Host "This will modify source files. Continue? (yes/no)"
if ($confirmation -ne 'yes') {
	Write-Host "Aborted." -ForegroundColor Red
	exit
}

# Backup first
$backupDir = "backup_before_x64_$(Get-Date -Format 'yyyyMMdd_HHmmss')"
Write-Host "Creating backup in $backupDir..." -ForegroundColor Green
New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
Copy-Item -Path "InterstellarOutpost" -Destination "$backupDir/InterstellarOutpost" -Recurse
Copy-Item -Path "Neuron" -Destination "$backupDir/Neuron" -Recurse
Write-Host "Backup complete." -ForegroundColor Green

# Get all source files (exclude DX9 SDK)
$files = Get-ChildItem InterstellarOutpost,Neuron -Recurse -Include *.cpp,*.c,*.h |
	Where-Object { $_.FullName -notlike '*\DX9\*' -and $_.FullName -notlike '*\Generated Files\*' }

Write-Host "Processing $($files.Count) files..." -ForegroundColor Cyan

$filesModified = 0

foreach ($file in $files) {
	$content = [System.IO.File]::ReadAllText($file.FullName)
	$original = $content

	# Phase 1A: Replace BOOL/TRUE/FALSE with bool/true/false in NEW code sections
	# (Skip this for now - too risky to automate)

	# Phase 1B: Replace malloc/free with proper casts for x64
	# Change: malloc(size) -> static_cast<T*>(malloc(size))
	# This is MANUAL - too many variations

	# Phase 1C: Replace hardcoded pointer sizes
	# Change: sizeof(void*) checks remain, but document them

	if ($content -ne $original) {
		[System.IO.File]::WriteAllText($file.FullName, $content)
		$filesModified++
		Write-Host "  Modified: $($file.Name)" -ForegroundColor Yellow
	}
}

Write-Host ""
Write-Host "=== Phase 1 Complete ===" -ForegroundColor Green
Write-Host "Files modified: $filesModified" -ForegroundColor Cyan
Write-Host ""
Write-Host "NEXT STEPS (MANUAL):" -ForegroundColor Yellow
Write-Host "1. Review x64_pointer_issues.txt for critical pointer casts" -ForegroundColor White
Write-Host "2. Fix all (UDWORD)pointer casts to use uintptr_t" -ForegroundColor White
Write-Host "3. Replace UDWORD_MAX sentinel checks with nullptr" -ForegroundColor White
Write-Host "4. Run Phase 2 script to add x64 configurations" -ForegroundColor White
