# three_in_a_row
# Three in a Row — Prototype (OpenGL / C++)

A simple prototype of a **match-3 puzzle game** (similar to *Bejeweled* or *Candy Crush*) built with **C++ and OpenGL** using **GLFW** for window management.

This version focuses on **core gameplay logic**, **basic rendering**, and one **visual enhancement feature** — *Screen Space Ambient Occlusion (SSAO)-inspired soft shadows*.


https://github.com/user-attachments/assets/26a9d86d-fcbb-48c7-a4da-039cf391e173


---

## Overview

The game displays a **7×7 board** of colored shapes.  
Players can click and swap adjacent cells to make lines of three or more matching shapes.  
When matches are made, the shapes **fade and disappear**, and new ones **fall from above**.

This prototype was created as part of a team project to implement:
- a **base rendering system**
- a **functional match-3 mechanic**
- and **one visual feature** for visual improvement.

---

## Features

 **Five shape types:** Circle, Square, Triangle, Star, Hexagon  
 **Soft shadow effect** under each shape (feature implementation)
 **Mouse interaction:** click, select, swap, hover highlight  
 **Match detection:** finds and removes horizontal/vertical lines of 3+  
 **Gravity & refill:** empty cells refill automatically  
 **Smooth hover animation** and subtle specular highlights  
 **Minimal OpenGL-based rendering**, no external game engine used

---

## Tech Stack

| Component | Technology |
|------------|-------------|
| **Language** | C++17 |
| **Graphics API** | OpenGL (Immediate Mode) |
| **Windowing / Input** | GLFW |
| **Libraries** | `<GLFW/glfw3.h>`, `<cmath>`, `<vector>`, `<cstdlib>` |
| **Rendering Feature** | SSAO-inspired Soft Shadows |

---

##  How to Build & Run

### 1. Prerequisites
Make sure you have:
- C++17 compiler (`g++` or `clang++`)
- [GLFW library](https://www.glfw.org/) installed
- OpenGL development headers

### 2. Compile

```bash
g++ main.cpp -o ThreeInARow -lglfw -framework OpenGL
