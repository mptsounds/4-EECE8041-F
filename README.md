# EmbedGuard - Real-time Security System with Motion Sensing, Access Control & Alerts

This repository contains the firmware components for a physical security system prototype. This was a 4-month Capstone/Final Year Project at Conestoga College under the Embedded Systems Development Program (Winter 2026).

EmbedGuard was developed to improve protection in highly restricted areas such as server rooms, laboratories, and small data centers, by complementing or replacing traditional CCTV-based building security setups.


## 1. Codebase Structure

This repository includes the following major components:

- **maincontrol/** – C-based offline Main Control Hub that autonomously handles user authorization, alerts and system health checks (codebase structure is documented in main.c)
- **communication/** – C-based wireless access point and communication bridge between the main control hub and vision module
- **webui/** - simple web UI built with Javascript to display real-time system statuses, active alerts, and captured intruder faces
- **vision/** – standalone Python-based camera and image processing module to extract the intruder's face from recorded footage

## 2. Project Context

### 2.1. Problem Statement & Proposed Solution
In many buildings, security is mainly handled using CCTV cameras and manual monitoring. However, these methods are mostly passive and not always suitable for sensitive environments. For example, CCTV cannot always be installed inside highly restricted areas due to privacy rules, and audit logs are typically only utilized after, not during a break-in. This creates opportunities for unauthorized access, theft, or tampering, especially during non-working hours when monitoring is minimal.

Aimed to address these challenges, EmbedGuard is set up to independently monitor a single room, detect human presence in real time, and trigger an immediate alert sequence that can be easily customized to suit the nature of said room and integrate with existing on-site security measures.

<img width="8192" height="5460" alt="PosterR3" src="https://github.com/user-attachments/assets/764e3c76-7caa-4185-b8a1-40194afee776" />

### Physical Components Placement

The bulk of the system is placed in a tamper-proof case with fail-safes for power outages. The the motion sensor is mounted on the ceiling and the standalone camera module is hidden elsewhere in the room. When unauthorized activity is detected, alerts are sent to a remote monitoring interface, and an optional camera system can be turned on to record evidence (the person’s activity and face). This approach provides fast, room-level detection and response, improving safety in sensitive environments while keeping the system simple and cost-effective.

<img width="861" height="529" alt="image" src="https://github.com/user-attachments/assets/144c3a5c-d1db-4efb-891f-dc6a5b14aca8" /> 

### 2.2. System States

<img width="975" height="535" alt="image" src="https://github.com/user-attachments/assets/bd53208e-f582-4a0b-8361-f2be7db462ba" />

EmbedGuard had been demonstrated to function reliably, consistently and autonomously (with no user interference) for the below scenarios:

| Demo Scenario Name               | Starting System State    | Scenario Description |
|----------------------------------|--------------------------|----------------------|
| **System Boot**                      | ARMED                    | System powers on (initial boot or reboot) with the room presumed to be empty. The motion sensor is always **activated** in ARMED state. Suspicious movement patterns triggers the ALERT state, which can only be disabled after the room is manually inspected. [View demo video here.](https://drive.google.com/file/d/1TCOQwz2STI-NZ_swuD6wDV8Ycon3ELED/view?usp=drive_link) |
| **Unauthorized Tap (Empty Room)**    | ARMED                    | Unauthorized card is tapped from outside the empty room. The system denies access and remains ARMED. |
| **Unauthorized Tap (Occupied Room)** | DISARMED                 | Unauthorized card tapped while an authorized user is inside. System partially arms itself (enters CAUTIONED State) after repeated taps until a timer expires.
| **Pre-existing Intruder In Room**    | ARMED                    | An intruder hides in the room during system boot or restart. Because the system defaults to an ARMED state upon power-on, any erratic movement by the intruder is caught and immediately triggers an alert.
| **Error During Boot/ Health Check**  | Any state except ERROR   | When a critical subsystem fails during boot or a periodic check (e.g. motion sensor unplugged, ESP8266 server down etc.), the system transitions into ERROR state until manually verified and rebooted.


## 3. System Architecture

### 3.1. Hardware
The current prototype consists of 5 subsystems or physical modules:
| Subsystem                 |  Hardware Representation           | Main Function                                          | Communication Protocols               |
|---------------------------|------------------------------------|--------------------------------------------------------|---------------------------------------|
| **Access Control Unit**       | RFID Reader(s) (MFRC522)           | Identify user’s card ID                                | SPI, GPIO (interrupt)                 |
| **Human Detection Unit**      | HMMD mmWave Sensor(s) (S3KM1110)   | Detect human movement and filter out false positives   | UART (interrupt), RS485               |
| **Main Control Unit**         | STM32F411RE                        | Decision making (system states)                        | SPI, GPIO, UART, timer (interrupt)    |
| **Communication & UI Unit**   | ESP8266 + OLED                     | Display alerts & status                                | UART, Wi-Fi, HTTP                     |
| **Standalone Vision Unit**    | Raspberry Pi + Camera              | Record & detect intruder face                          | Wi-Fi, HTTP, MIPI CSI-2               |

System block diagram:
<img width="975" height="695" alt="image" src="https://github.com/user-attachments/assets/386de864-587e-43d4-9467-f9044306988c" />

### 3.2. Firmware & Software
The system consists of these main firmware and software layers:
- **Wired Communication - Main Control Unit (STM32)**: Dictates system states, manages real-time response of core features (access control, intruder detection, peripheral checks, sleep mode etc.)
- **Wireless Communication**:
  - **Camera & Media Server (Raspberry Pi)**: Records video on trigger, extracts intruder face from footage with computer vision, stores video and image files locally (for privacy protection and auditing).
  - **Main Web Server (ESP8266)**: secure Wi-Fi access point, dashboard host, 2-way communication with the Main Hub.
  - **Web UI/Dashboard (Device Browser)**: User Interface to view system statuses and interact with the system.

Block diagram of the **Wireless Communication Layer**:
<img width="1170" height="800" alt="image" src="https://github.com/user-attachments/assets/cd7db75f-b489-43d8-8d9a-ded5964bdcf7" />

### 3.3. Tech Stack
| Component                        | Notable Features & Technologies               |
|----------------------------------|-----------------------------------------------|
| Backend (STM32)                  | HAL functions, reduced power consumption (PWR_SLEEPENTRY_WFI) |
| Backend (Servers)                | HTML, Flask, Cross-Origin Resource Sharing(CORS), static IP; ESP AsyncWebServer, DNS, LittleFS |
| Frontend (Web UI)                | HTML, CSS, JavaScript |
| Computer Vision (Raspberry Pi)   | Linux, OpenCV (frame processing, Haar cascade classifier) |
| DevOps & Infra                   | version tracking (Git, GitHub), unit testing (Unity) |

### 3.4. Reliability & Safety Highlights 
Safety, reliability and modularity are paramount for any embedded system. During development, attention were paid to the below aspects of the **Main Control Unit**:
- **Real-time system response**: non-blocking delays & timers, simplified ISRs, custom ISRs priorities
- **Deterministic memory management**: fixed-width variable types, circular buffers, 
- **Logic fail-safes & testing**: unit testing, loop timeouts, edge case handling
- **Basic physical & network security**: highly restricted physical access to hardware components, rejecting undefined UART commands, role-based card authorization, restricted user interactions with Web UI, hidden Wi-Fi credentials etc.

*More system improvements and security recommendations are listed below.*


## Appendix - Additional Information

### Capstone Project Scope
Most physical security systems require rigorous, iterative testing. The EmbedGuard prototype should be considered the *first phase of a multi-phase product development project* to deliver a fully functional product. The following requirements describe the final functionality of the EmbedGuard system in this first phase and the features that add value beyond basic security operations.

- The system detects motion within restricted areas using an RF-based motion sensor.
- The system supports RFID-based access control to distinguish authorized & unauthorized users.
- The system processes sensor and authorization data using a central embedded controller.
- The system activates a silent alert when unauthorized access or intrusion is detected.
- The system displays system status and alert messages on an OLED display.
- The system transmits wireless remote alarm notifications to external monitoring systems.
- The system commands a standalone Raspberry Pi–based camera system (that can be easily decoupled from the final product according to the client’s needs) to start recording during unauthorized access events.
- The standalone camera system captures video and image frames (including face images), displays the intruder’s face (if available) on the web interface, and stores the data locally for later review.
- The system operates using real-time, non-blocking embedded logic suitable for continuous monitoring.

### Out-of-Scope Features
For this first phase, some elements have been simplified to speed up the development process with a focus on real-time system response logic. Below are some out-of-scope features for the course demonstration, but should be added to the actual product:
- Performing full facial recognition or identity matching or transitioning to/ from the Alert state if the standalone camera system does not detect a human face. This requires rigorous testing and careful vetting of the computer vision training data to detect human faces in various lighting conditions, clothing types (e.g. masks), across age ranges, gender, ethnicity, etc.
- Synchronized list/table of authorized users or access logging to the web interface, connecting to any database structure (offline or cloud-based) or non-private network. Implementing this requires careful consideration for cybersecurity features (handshakes, data encryption, using HTTPS protocol instead of HTTP).
- Any physical electronic door locking mechanism (e.g. locking/unlocking a physical door) or processing physical door-related logic, including having a “Press to exit” button, which is standard in most buildings. This can be easily added later in other product development phases.
- Having an Admin/Building Facility staff role that can override all system states by tapping their card. This should be explored through a series of interviews or discussions with potential clients.
- Monitoring multiple rooms at once.

### List of unit tests passed
#### OLED Module
| Test Case | Purpose | Example Input | Expected Output |
|----------|----------|----------|----------|
| A. Display Initialization | Verify SPI driver routing. | runOledTest() | Calls display string with "Monica's OLED!" |
| B. State Rendering | Verify FSM triggers correct screen warnings. | updateOledSystemState(SYS_STATE_ALERT) | Renders "DO NOT ENTER!" in macro RED (for red text). |
| C. String Buffer Overflow | Ensure long RFID UIDs don't crash display. | uid = "ABCD-1234-EFGH-5678-IJKL-9012-MNOP..." | Hardware call successful; String safely truncated. |
#### RFID Card Authorization Module
| Test Case | Purpose | Example Input | Expected Output |
|----------|----------|----------|----------|
| A. Valid Admin Tap | Verify recognized 4-byte UIDs grant access. | uid = {0xF0, 0x1E, 0x7A, 0xA5} | Returns 1 (Access Granted). |
| B. Unauthorized Card | Ensure unregistered cards are rejected. | uid = {0xAA, 0xBB, 0xCC, 0xDD} | Returns 0 (Access Denied). |
| C. Null Pointer Handling | Prevent hard faults from corrupted SPI scans. | uid = NULL | Returns 0 (Safely rejected). |
#### Motion Module
| Test Case | Purpose | Example Input | Expected Output |
|----------|----------|----------|----------|
| A. Valid Data Extraction | Extract integers from mmWave UART strings. | "Dist: 15 cm" | Distance 15 is stored in buffer. |
| B. Duplicate/Out-of-Bounds | Filter out physical sensor noise. | Repeating values OR Dist: > 600 cm | Ignored; buffer head does not advance. |
| C. Buffer Wrap-Around | Test circular buffer array limits. | 11 continuous valid distance readings | Buffer array head safely wraps back to index 1. |
#### ESP Module
| Test Case | Purpose | Example Input | Expected Output |
|----------|----------|----------|----------|
| A. Successful HTTP 200 | Identify correct Pi Server responses. | "HTTP code: 200" | Returns 0 (Success). |
| B. Hardware/Network Disconnect | Catch server unreachable errors. | "HTTP code: -1" | Returns -1 (Triggers hardware fault). |
| C. Garbage UART Data | Ignore ESP8266 boot logs to prevent crashes. | "ets Jan 8 2013,rst cause:2" | Returns 0 (Ignored safely). |
#### System States Module Module
| Test Case | Purpose | Example Input | Expected Output |
|----------|----------|----------|----------|
| A. Normal Entry | Standard access flow. | SYS_STATE_ARMED + Normal User (Role 0) | State -> SYS_STATE_DISARMED. Occupancy = 1. |
| B. Caution Trigger | Handle repetitive unauthorized attempts. | SYS_STATE_DISARMED + 3 invalid taps | State -> SYS_STATE_CAUTIONED. Invalid count = 3. |
| C. Caution Lockout | Enforce temporary lockouts. | SYS_STATE_CAUTIONED + Valid User tap | Access Denied. State remains SYS_STATE_CAUTIONED. |
| D. Security Denied (Armed) | Prevent guards from entering during normal monitoring. | SYS_STATE_ARMED + Security (Role 1) | Access Denied. State remains SYS_STATE_ARMED. |
| E. Security Allowed (Alert) | Allow guards to enter an active crime scene. | SYS_STATE_ALERT + Security (Role 1) | Access Granted. State remains SYS_STATE_ALERT. |
| F. Normal Denied (Alert) | Block normal staff during lockdown. | SYS_STATE_ALERT + Normal User (Role 0) | Access Denied. State remains SYS_STATE_ALERT. |
| G. Security Exit Clears Alert | Clear alarm only when the guard vacates. | SYS_STATE_ALERT + Occupancy = 1 + Security taps out | State -> SYS_STATE_ARMED. Occupancy = 0. |
#### Health Check Module
| Test Case | Purpose | Example Input | Expected Output |
|----------|----------|----------|----------|
| A. Warmup Bypass | Prevent false alarms while system boots. | currentTick = 4000 (Under 5000 ms warmup) | Returns 0 (Checks bypassed/Healthy). |
| B. ESP Timeout | Detect disconnected Wi-Fi. | lastEspPongTick > 12000 ms old | Returns -1 (Fault triggered). |
| C. Motion Timeout | Detect disconnected mmWave sensor. | lastMotionRxTick > 3000 ms old | Returns -1 (Fault triggered). |
| D. Total System Meltdown | Handle simultaneous hardware failures. | Motion, ESP, and RFID drop offline at once | All module checks return -1; FSM -> ERROR. |

### Recommendations for future development
- Implementation the out-of-scope features.
- Replacing the STM32F411RE and ESP8266 with a combined, more cost-effective solution.
- Raspberry Pi:
  - Replace this module with a more cost-effective solution (e.g. ESP32 running TinyML).
  - Implement camera subsystem health check.
- PCB design for all components to go into the tamper-proof box.
- Using hashing or encryption to protect all sensitive information, including but not limited to: access card details, network credentials, multimedia contents etc.
- Using an RTOS to leverage built-in features for task priorities, logging, power management.
- Using FlowFuse Dashboard (or similar tech) for the Web UI, for better integration flexibility and built-in security encryption features.
- More entensive unit and integration testing.

### Contributors

* **Monica Tong** – Systems Architecture & Integration, Main Control Unit (System States, Health Check), Communication & UI Unit (ESP8266 Server, Web UI, OLED), Unit Testing.
* **Rojan Joy** – Electronics Hardware Architecture & Schematics, Main Control Unit (ESP8266 Integration), Computer Vision Unit (Raspbery Pi Server, ESP8266 Integration).
* **Kiruthika Arumugam** – Human Detection Unit.
* **Akash Malaviya** – Access Control Unit.

<!-- TODO: add accessibility features (table of contents, image caption), hyperlinks -->
