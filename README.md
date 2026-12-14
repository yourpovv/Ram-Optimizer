<div align="center">

# Ram Optimizer

**working-set trimmer for Windows**

![License](https://img.shields.io/badge/license-MIT-blue.svg)
![Language](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)

</div>

# Features

| Feature           | Description                                                             |
|-------------------|-------------------------------------------------------------------------|
| Check memory      | Total, used, and available memory                                       |
| Biggest processes | Which apps are using the most memory                                    |
| Free up memory    | Trim app memory and leftovers                                           |
| Deep clean        | App memory, file cache, leftovers                                       |
| Watch memory      | Auto-cleans while leftover passes 1 GB and free drops below 2 GB, at most once a minute |


# Note

Trimming moves idle pages to standby and Windows
pages them back on demand so if any memory returns the usage goes up again (which is normal)

# Verify it works

Available hardly changes after a purge which is honestly expected. Windows counts leftover memory as available so Available can't show it, so do this instead:

1. **Task Manager**: Performance tab in Memory (note the free and cached)
Run `Deep clean`.
2. **RAMMap**: Use Counts tab (run as admin). Note the standby and modified, run `Deep clean`, press `F5` and both should drop to near zero
3. **Counters**: Run `typeperf "\Memory\Standby Cache Reserve Bytes" "\Memory\Standby Cache Normal Priority Bytes" "\Memory\Standby Cache Core Bytes" -sc 1` before and after running `Deep clean`, the sum should drop by roughly the amount reported. if it fails then just run `LODCTR /R` as admin and restart your pc

# Download

[Download here](https://github.com/yourpovv/Ram-Optimizer/releases/tag/V1.0.0) or build from source with `build.bat`

## Build

Needs **Visual Studio** (Desktop development with C++) or MinGW `g++`

| Command          | What it does                  |
|------------------|-------------------------------|
| `build.bat`      | Builds `build\optimizer.exe`  |
| `build.bat test` | Builds and runs the tests     |

## Tray

Opening the app also puts an icon beside the clock. It shows how much memory is in use, and it keeps
running when you close the window. Click it to open the window. Right-click it for the menu:

| Menu             | What it does                                                        |
|------------------|---------------------------------------------------------------------|
| Memory in use    | Live split of memory in use, leftover and free                      |
| Free up memory   | Same as in the window                                               |
| Deep clean       | Same as in the window                                               |
| Auto clean       | Clears leftover memory when free memory drops below 1, 2 or 4 GB    |
| Biggest apps     | The five apps that hold the most memory                             |
| Options          | Start with Windows, keep running when closed, number on the icon    |
| Quit             | Stops the tray                                                      |

A shield means Windows asks for permission. Once you allow it, the tray keeps those rights until you quit.

Auto clean runs at most once a minute and needs at least 1 GB of leftover memory. It waits while a game is
full screen unless you turn that off.

**Start with Windows** copies the app to `C:\Program Files\Ram Optimizer` and adds a Task Scheduler task
named `Ram Optimizer`, so it starts with administrator rights and no prompt. After you build a new version,
turn the option off and on again to update that copy. Turning it off removes the task but leaves the copy.

Options are saved in the registry under `HKEY_CURRENT_USER\Software\YourPOV\Ram Optimizer`.

## Command line

Run these from an administrator terminal. Each one skips the menu and waits for Enter before it closes.
The exit code is `0` when the task worked and `1` when it failed.

| Flag            | Runs           |
|-----------------|----------------|
| `--free-memory` | Free up memory |
| `--deep-clean`  | Deep clean     |
| `--watch`       | Watch memory   |

## License

[MIT](LICENSE) © [YourPOV](https://github.com/yourpovv)
