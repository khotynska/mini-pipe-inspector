# Mini Pipe Inspector — scanning sensing prototype (Arduino, Wokwi)

A small embedded prototype, simulated in [Wokwi](https://wokwi.com), built to practise the core loop of a robot's sensing module: **sense → filter → decide → act → log**.

It was inspired by the water-pipe inspection robot I'm developing as CTO in a 3-person student startup team. This prototype is a **learning step**, not the robot's final sensor set (see [Limitations](#limitations-and-what-the-real-robot-needs)).

**▶ Live simulation:** _<https://wokwi.com/projects/481892101611181057>_

![](image-1.png)
![](image-2.png)

## What it does

- A **servo** sweeps an **ultrasonic distance sensor (HC-SR04)** from 0° to 180°, like a robot's scanning head.
- At each angle it takes 5 readings and uses the **median**, so single noisy readings don't trigger false alarms.
- A **DHT22** measures humidity and temperature. In this demo, humidity ≥ 70% is treated as a moisture alarm.
- Each step is classified and signalled with **LEDs** and a **buzzer**:

| Status  | Condition                                  | Output            |
|---------|--------------------------------------------|-------------------|
| OK      | nothing closer than 50 cm, humidity normal | green LED         |
| WARNING | obstacle 20–50 cm                          | yellow LED        |
| ALERT   | obstacle < 20 cm **or** humidity ≥ 70%     | red LED + beeping |

- Every measurement is logged to Serial as **CSV**:
  `time_ms, angle_deg, distance_cm, humidity_pct, temp_c, status`
  After each sweep it prints a summary: the closest obstacle and its angle.

## Project structure

| File            | Purpose |
|-----------------|---------|
| `sketch.ino`    | The Arduino program: sensing, filtering, decision logic, outputs, logging |
| `diagram.json`  | The circuit for Wokwi: parts, positions and wiring |
| `libraries.txt` | Libraries Wokwi installs (DHT sensor library, Servo) |

## Hardware (simulated)

| Component                          | Arduino Uno pin |
|------------------------------------|-----------------|
| HC-SR04 TRIG / ECHO                | D9 / D10        |
| Servo signal                       | D6              |
| DHT22 data                         | D2              |
| LEDs green / yellow / red (220 Ω)  | D4 / D5 / D7    |
| Buzzer                             | D8              |

## How the code works

- **`setup()`** runs once: configures pins, attaches the servo, starts the DHT22, prints the CSV header.
- **`loop()`** runs forever, with two independent timers based on `millis()`:
  - every **2 s**: read humidity and temperature (the DHT22's minimum interval);
  - every **0.3 s**: one scan step → measure distance → classify → update LEDs and buzzer → log → move the servo 15°.
- **Distance:** `pulseIn()` measures the echo time; distance = time × 0.0343 cm/µs ÷ 2 (sound goes there and back).
- **Median filter:** 5 readings are sorted and the middle one is used. Unlike an average, the median ignores single outliers such as stray echoes.
- **Sweep:** the angle changes by ±15° per step and reverses direction at 0° and 180°.

## Design decisions

- **Non-blocking loop (`millis()` instead of `delay()`)** so scanning, sensing and alerts don't freeze each other.
- **Median filtering**, because real sensors produce outliers.
- **Simple, readable rule-based classification**, so thresholds are easy to tune.
- **CSV logging**, so the data can be plotted or analysed in Python later.

## How to try it

1. Open the Wokwi link above and press ▶.
2. Click the HC-SR04 and drag the distance slider below 50 cm, then below 20 cm, to see WARNING and ALERT.
3. Click the DHT22 and raise humidity above 70% to trigger the moisture alarm.
4. Watch the Serial Monitor for the CSV log and sweep summaries.

## Limitations and what the real robot needs

Our robot works in **water-filled pipes**, and this prototype deliberately stays simple, so some parts would change on real hardware:

- **HC-SR04 works only in air.** Underwater, the robot would need a **waterproof sonar**. The echo principle and the filtering stay the same, but the speed of sound in water is ~1480 m/s instead of 343 m/s.
- **The DHT22 can't detect leaks in a full pipe** (humidity there is always 100%). On the real robot, a humidity sensor makes sense **inside the sealed enclosure**, to warn about water getting into the electronics.
- **Leak detection** in water-filled pipes typically uses **pressure** and **acoustic** sensing, plus a **camera** for visual defects.

## Next steps

- Move to a real microcontroller (ESP32) with waterproof sensors for our MVP.
- Add pressure and acoustic inputs and test leak-detection logic.
- Try simple computer-vision defect detection on pipe images.
- Stream the data to a dashboard.
