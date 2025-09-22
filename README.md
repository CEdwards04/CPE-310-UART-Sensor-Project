# Dual Tiva LaunchPad System — Temperature Monitor & Controller

## Project Overview
This project uses **two TI Tiva C Series LaunchPad boards (TM4C123GH6PM)** to implement a simple monitoring and control system.  

- **Monitor Board (Board A)**  
  - Reads sensor data (temperature + motion).  
  - Determines operating state (Idle, Cooling, Heating).  
  - Sends temperature data via **UART1**.  
  - Drives onboard LEDs based on motion detection and current state.  

- **Controller Board (Board B)**  
  - Receives temperature characters via **UART1**.  
  - Echoes the received characters to a terminal via **UART0**.  

---

## Features

### Monitor Board (Board A)
1. **Temperature Measurement**  
   - Reads analog temperature sensor value.  
   - Converts raw value into **Celsius** and **Fahrenheit**.  
   - Sends both values as characters over **UART1** to Board B.  

2. **Threshold State Checking**  
   - Compares measured temperature against defined thresholds.  
   - Sets **current state** as:  
     - `Idle` → within threshold  
     - `Cooling` → above threshold  
     - `Heating` → below threshold  

3. **Motion Detection + LED Response**  
   - Samples a motion detector input.  
   - If motion is detected, uses `switch` logic on the current state:  
     - **Red LED** → Heating  
     - **Blue LED** → Cooling  
     - **Green LED** → Idle  
   - LED remains on for **3 seconds**, then turns off.  

---

### Controller Board (Board B)
- Single responsibility:  
  - Receives temperature data characters from **UART1**.  
  - Echoes the characters via **UART0** to a connected terminal (e.g., PuTTY).  

---

## System Architecture
