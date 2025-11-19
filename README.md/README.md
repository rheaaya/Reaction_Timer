# Reaction Timer (ENSC 351 – Assignment 1)

This project implements a **Reaction Timer** using an embedded system platform.  
The program measures how quickly a user responds to a randomized LED trigger using a joystick input.

## 🔥 Features
- Randomized LED trigger delay
- Microsecond-precision reaction time measurement
- Joystick input with HAL-based interrupt handling
- Clean modular structure:
  - `hal/` → hardware abstraction layer  
  - `app/` → application logic  
  - `src/` → time measurement logic  
- Built using **CMake**

## 📁 Project Structure
as1/
│
├── app/
│ ├── CMakeLists.txt
│ └── src/reaction_timer.c
│
├── hal/
│ ├── include/hal/
│ │ ├── joystick.h
│ │ └── led.h
│ └── src/
│ ├── joystick.c
│ ├── led.c
│ └── trigger.c
│
├── CMakeLists.txt
└── README.md

## ⚙️ How to Build
From the project root:

bash
mkdir build
cd build
cmake ..
make
./reaction_timer
## 👩‍💻 Author
**Riya Sondhi**  
SFU – ENSC 351 (Embedded Systems)
