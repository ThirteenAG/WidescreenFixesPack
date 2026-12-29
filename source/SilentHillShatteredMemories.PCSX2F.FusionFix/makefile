CONFIGURATION ?= Release
.PHONY: all clean
all:
	powershell -NoProfile -ExecutionPolicy Bypass -File "../Shared/Console/BuildEE.ps1" -Project module.json -Configuration "$(CONFIGURATION)"
clean:
	powershell -NoProfile -ExecutionPolicy Bypass -File "../Shared/Console/BuildEE.ps1" -Project module.json -Configuration "$(CONFIGURATION)" -Clean
