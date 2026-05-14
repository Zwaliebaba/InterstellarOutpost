# add-x64-configuration.ps1
# Adds x64 platform to .vcxproj files
# Run from repository root

Write-Host "=== Adding x64 Platform Configuration ===" -ForegroundColor Cyan

$projects = @(
	"InterstellarOutpost/InterstellarOutpost.vcxproj",
	"Neuron/Neuron.vcxproj"
)

foreach ($projPath in $projects) {
	if (-not (Test-Path $projPath)) {
		Write-Host "ERROR: Project not found: $projPath" -ForegroundColor Red
		continue
	}

	Write-Host "Processing: $projPath" -ForegroundColor Yellow

	# Load XML
	[xml]$proj = Get-Content $projPath
	$ns = @{msb = "http://schemas.microsoft.com/developer/msbuild/2003"}

	# Check if x64 already exists
	$existingX64 = Select-Xml -Xml $proj -Namespace $ns -XPath "//msb:ProjectConfiguration[@Include='Debug|x64']"
	if ($existingX64) {
		Write-Host "  x64 configuration already exists, skipping." -ForegroundColor Green
		continue
	}

	Write-Host "  Adding x64 platform configurations..." -ForegroundColor Cyan

	# This is a template - manual editing recommended
	Write-Host "  MANUAL EDIT REQUIRED:" -ForegroundColor Red
	Write-Host "    1. Open $projPath in Visual Studio" -ForegroundColor White
	Write-Host "    2. Configuration Manager > Active Solution Platform > New > x64" -ForegroundColor White
	Write-Host "    3. Copy settings from: Win32" -ForegroundColor White
	Write-Host "    4. Update library paths to x64 equivalents" -ForegroundColor White
	Write-Host "    5. Set output directories: x64\Debug, x64\Release" -ForegroundColor White
}

Write-Host ""
Write-Host "=== Configuration Notes ===" -ForegroundColor Yellow
Write-Host "After adding x64 platform, verify:" -ForegroundColor White
Write-Host "  - Library paths point to x64 libs (not Win32)" -ForegroundColor White
Write-Host "  - Output directories use x64 folder" -ForegroundColor White
Write-Host "  - Platform Toolset is v143 or later" -ForegroundColor White
Write-Host "  - Windows SDK version is current" -ForegroundColor White
Write-Host ""
Write-Host "DirectX 9 x64 support:" -ForegroundColor Cyan
Write-Host "  - Use DirectX End-User Runtimes (June 2010)" -ForegroundColor White
Write-Host "  - Or migrate to DirectX 11/12 (recommended)" -ForegroundColor White
