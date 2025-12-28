# Educational Ransomware - Cybersecurity Experiment

**⚠️ VERY IMPORTANT LEGAL AND ETHICAL WARNING ⚠️**

This repository is **EXCLUSIVELY FOR EDUCATIONAL PURPOSES** and is part of a demonstrative video explaining how basic ransomware works.

Creating, compiling, executing, or distributing malware outside of a controlled and isolated environment is **ILLEGAL** in most countries (including the US, EU, Spain, and Latin America).

**DO NOT use this code on any real machine or on networks connected to the Internet.**  
**DO NOT distribute the generated binaries.**  
**DO NOT attempt to infect third-party systems.**

This project is intended **only** for cybersecurity students, ethical hacking enthusiasts, programmers, and forensic analysts who wish to understand the basic mechanisms of ransomware in a **100% isolated environment** (virtual machines with no external network access are strongly recommended).

Any misuse is the sole responsibility of the user. The author is not responsible for improper use of this material.

---

## Project Description

This repository contains the source code used in the educational YouTube video **"I BUILT A VIRUS THAT KIDNAPS ALL YOUR FILES - THIS IS HOW IT WORKS"**.

The goal is to transparently and safely demonstrate:
- How an attacker can distribute ransomware through social engineering (fake website).
- The basic operation of symmetric encryption applied to files.
- The critical importance of backups and good security practices.
- How recovery works using the decryption key (only possible here because this is a controlled experiment).

All code is intentionally simple, not optimized for real-world malicious use, and includes educational comments.

---


> **Important note**: Currently **only the Linux version is functional**. The Windows and macOS versions are under development and should not be compiled or used.

---

## Compilation and Usage (ONLY IN A CONTROLLED ENVIRONMENT)

### Prerequisites (Linux)

```bash
sudo apt install build-essential libssl-dev libcurl4-openssl-dev
```
### Optional for obfuscation: upx-ucl

```bash
sudo apt install upx-ucl
```
### Decrypt files (decrypt tool - Linux)

```
cd decrypt
gcc -o decrypt_tool_linux decrypt.c -lssl -lcrypto -Wall
./decrypt_tool_linux <32-byte_key_in_hex> <folder>
```

### Compile ransomware (Linux only - safer.c)

```
cd files/linux
gcc -o ransom_linux safer.c -lssl -lcrypto -lcurl -pthread -O3 -Wall
```

### Optional: basic evasion techniques (for educational/demo purposes only)

```
# Strip debugging symbols
strip --strip-all ransom_linux

# Compress/obfuscate (reduces size and alters static signatures)
upx --best ransom_linux -o SpyTech_ControlPanel_Linux.bin
```

### We repeat: DO NOT execute the resulting binary outside of an isolated virtual machine.

```
cd server
python3 -m venv venv
source venv/bin/activate
pip install flask
python3 server.py
```

## Fake Website

```
Simply open frontend/index.html in a browser or serve it with any local web server.
```

## Real-World Security Recommendations (THE MOST IMPORTANT PART)
##### To protect yourself in real life:

Follow the 3-2-1 backup rule: 3 copies, on 2 different media, 1 off-site.
Never run files from unknown sources.
Keep your operating system and applications up to date.
Use updated antivirus/EDR and enable ransomware protection features.
Disable macros in Office and be cautious with email attachments.
Common sense: If something seems too good to be true or overly urgent, it's probably a trap.

---

About the Author
This project was created by a cybersecurity student and enthusiast as part of personal learning. The code is basic, may contain bugs, and does not represent advanced techniques used by real threat actors.
The goal is to learn how to defend, not how to attack.
If you're a cybersecurity student and have technical questions or ethical suggestions for improvement, feel free to open an issue!

---

## Final warning: Knowledge is power. Use it responsibly to protect systems, never to harm them.


