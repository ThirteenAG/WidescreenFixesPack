[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Project,
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release',
    [switch]$Clean
)
$ErrorActionPreference = 'Stop'
$options = @{ Project = $Project; Clean = $Clean }
if ($Configuration -eq 'Debug') {
    $options.Defines = @('WFP_CONSOLE_DEBUG')
}
& "$PSScriptRoot/../../../external/ps2sdk/plugins/build-module.ps1" @options
