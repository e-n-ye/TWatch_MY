# Windows Flash And Monitor Workflow

## Scenario: ESP-IDF Flash And Boot Log Capture On Windows

### 1. Scope / Trigger

- Trigger: building, flashing, monitoring, or capturing boot logs for this ESP-IDF firmware on Windows PowerShell
- Trigger: recovering from `COMx` busy errors, `idf.py` environment errors, or monitor sessions that do not return usable logs
- Scope: command contract for `build`, `flash`, `monitor`, and boot-log validation in the local Windows environment

### 2. Signatures

Primary command wrapper:

```powershell
Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py <command>
```

Required project-scoped variants:

```powershell
Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py build
Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py -p COM9 flash
Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py -p COM9 monitor
Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py -p COM9 flash monitor
```

Recovery commands:

```powershell
Get-Process python | Where-Object { $_.Path -like 'D:\Espressif\python_env\idf5.5_py3.12_env\Scripts\python.exe' } | Stop-Process -Force
git config --global --add safe.directory "*"
```

Raw serial fallback for boot log capture:

```powershell
$port = New-Object System.IO.Ports.SerialPort 'COM9',115200,'None',8,'One'
$port.ReadTimeout = 200
$port.DtrEnable = $false
$port.RtsEnable = $false
$port.Open()
Start-Sleep -Milliseconds 200
$null = $port.ReadExisting()
$port.RtsEnable = $true
Start-Sleep -Milliseconds 150
$port.RtsEnable = $false
$deadline = (Get-Date).AddSeconds(10)
while ((Get-Date) -lt $deadline) {
  $data = $port.ReadExisting()
  if ($data) { Write-Output $data }
  Start-Sleep -Milliseconds 150
}
$port.Close()
```

### 3. Contracts

#### Execution Environment Contract

- Every `idf.py` command must run from the firmware project directory that contains `CMakeLists.txt`
- Every fresh PowerShell session must activate ESP-IDF with `D:\esp32_idf\export.ps1` before invoking `idf.py`
- In this workspace, the reliable wrapper is `Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py ...`

#### Port Ownership Contract

- Flashing and monitoring require exclusive access to the selected serial port
- If `COM9` is busy, first suspect stale ESP-IDF Python monitor processes
- Kill lingering ESP-IDF Python processes before retrying `flash` or `monitor`

#### Monitor Contract

- Preferred operator command is `idf.py -p <port> flash monitor`
- If the monitor path hangs, times out, or the harness cannot preserve interactive output, split the flow:
  1. run `idf.py -p <port> flash`
  2. capture boot logs through raw serial access
- Raw serial capture is an accepted verification path for boot logs when `idf.py monitor` is operationally unreliable

#### Boot Log Validation Contract

For current early bring-up, a successful boot-log smoke test must show these lines:

- `bsp_board: board init: TTGO T-Watch S3`
- `bsp_isr: centralized isr routing skeleton ready`
- `bsp_bus_i2c: i2c gatekeeper task started`
- `bsp_bus_i2c: i2c gatekeeper ready`
- `app_system: system task started`
- `app_system: boot complete`

If these lines are missing, the board is not considered verified even if flashing succeeded.

### 4. Validation & Error Matrix

| Situation | Symptom | Likely Cause | Required Action |
|-------|---------|-------------|-----------------|
| `idf.py` not found or export-related failure | `CommandNotFoundException` or missing ESP-IDF tools | ESP-IDF environment not activated in current shell | rerun with `Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py ...` |
| running from wrong directory | `ninja: error: loading 'build.ninja'` or project resolution failure | command launched outside the real project directory | `cd` into the directory containing project `CMakeLists.txt`, then rerun |
| port busy during flash | `Could not open COM9` or `PermissionError(13, 'Access is denied')` | stale monitor or serial-owning process still attached | stop lingering ESP-IDF Python processes, then retry `flash` |
| monitor output not available | `flash monitor` times out or no usable log returned | interactive monitor not captured by current harness | switch to `flash` plus raw serial capture |
| git safety failure during repo commands | `fatal: detected dubious ownership in repository` | Windows user/permission mismatch | add safe directory entry and continue |

### 5. Good/Base/Bad Cases

#### Good

- `idf.py -p COM9 flash` completes successfully
- raw serial capture or `monitor` shows all expected bring-up lines
- no stale Python process continues holding the port after recovery

#### Base

- build succeeds
- flash initially fails because `COM9` is busy
- recovery command clears stale ESP-IDF Python processes
- second flash attempt succeeds and boot log is captured

#### Bad

- `idf.py` is run without `export.ps1`
- flash is run from `D:\esp32_idf` instead of the project directory
- `flash monitor` is treated as the only valid validation path even when the harness cannot preserve the monitor session
- boot verification is declared successful without checking expected app and BSP log lines

### 6. Tests Required

- Build validation:
  - assertion: `idf.py build` completes from the project directory
- Flash validation:
  - assertion: esptool connects to `ESP32-S3` and writes bootloader, partition table, and app image
- Boot-log smoke test:
  - assertion: boot log contains the required BSP and app startup markers listed above
- Port-recovery regression:
  - assertion: after killing stale ESP-IDF Python processes, `COM9` can be reopened for flashing
- Fallback logging path:
  - assertion: direct serial capture can retrieve a full reset-to-app_main boot sequence when `monitor` is not usable

### 7. Wrong vs Correct

#### Wrong

```powershell
cd D:\esp32_idf
idf.py flash monitor
```

Why wrong:

- wrong working directory
- no shell export
- ignores local execution-policy constraint

#### Correct

```powershell
cd D:\MY_Desk\esp32\Twatch\TWatch_MY
Set-ExecutionPolicy -Scope Process Bypass; D:\esp32_idf\export.ps1 ; idf.py -p COM9 flash
```

If monitor is unreliable in the current harness:

```powershell
Get-Process python | Where-Object { $_.Path -like 'D:\Espressif\python_env\idf5.5_py3.12_env\Scripts\python.exe' } | Stop-Process -Force
```

Then capture boot logs through raw serial access and validate the required startup lines.
