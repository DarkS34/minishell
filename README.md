# Minishell

A small Linux command-line shell written in C. It runs programs, connects them with pipes, redirects input and output, and manages background jobs.

Created by [@DarkS34](https://github.com/DarkS34) and [@alejandroluzuriaga](https://github.com/alejandroluzuriaga) for a university Operating Systems course.

## Requirements

- 64-bit Linux (x86-64). On Windows, use Ubuntu through WSL as explained below
- GCC. Tested with GCC 15.2 on Ubuntu 26.04

It does not run directly on Windows or macOS, because it uses Linux system calls and the included `libparser.a` library is compiled for Linux.

## 1. Open a Linux terminal

**On Linux:** open a terminal and go to step 2.

**On Windows:** open PowerShell as administrator and install Ubuntu:

```powershell
wsl --install -d Ubuntu
```

Restart the computer if asked, open **Ubuntu** from the Start menu and create your Linux username and password. Run all the following commands in that Ubuntu window.

## 2. Install the compiler

```bash
sudo apt update
sudo apt install -y build-essential git
```

Check that it works:

```bash
gcc --version
```

These commands are for Ubuntu and Debian. On other distributions, install `gcc` and `git` with your package manager.

## 3. Download the project

```bash
git clone https://github.com/DarkS34/minishell.git
cd minishell
```

## 4. Compile it

```bash
gcc -Wall -Wextra -no-pie myShell.c libparser.a -o myShell
```

`-no-pie` is required: without it, `libparser.a` cannot be linked.

## 5. Run it

```bash
./myShell
```

You will see a prompt with the current folder:

```
msh:~/home/user/minishell$
```

Type a command and press Enter. To leave, type `exit` or press `Ctrl + D`.

## What you can do

| Feature | Example |
| --- | --- |
| Run a program | `ls -l` |
| Connect programs with pipes | `cat myShell.c \| grep printf \| wc -l` |
| Read input from a file | `wc -l < myShell.c` |
| Save output to a file | `ls -l > files.txt` |
| Save errors to a file | `ls missing >& errors.txt` |
| Run in the background | `sleep 20 &` |
| Stop the current program | `Ctrl + C` |

### Built-in commands

| Command | Action |
| --- | --- |
| `cd [folder]` | Change folder. Without a folder, go to your home |
| `jobs` | List the background jobs |
| `fg [number]` | Wait for a background job in the foreground. Without a number, use the first one |
| `umask [mask]` | Show or change the default permissions of new files |
| `exit` | Close the minishell |

### Try it

```
sleep 20 &
jobs
fg 1
```

This starts a job in the background, lists it, and then brings it to the foreground until it finishes.

## Limitations

- Quotes are not supported: `echo "a b"` is not treated as a single argument.
- Up to 10 background jobs at the same time.
- `>` and `>&` overwrite the file. Appending with `>>` is not supported.
- A line with a syntax error (including `>>`) or with only spaces closes the minishell.
- `cd` cannot be combined with pipes.

## Files

| File | Contents |
| --- | --- |
| `myShell.c` | Source code of the minishell |
| `parser.h` | Interface of the command parser |
| `libparser.a` | Compiled parser library provided by the course |
