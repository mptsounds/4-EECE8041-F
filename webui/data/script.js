/* 
This is the main logic for the button toggle functionality 
on the ESP8266 web interface. 
IMPORTANT:
- This script assumes your ESP8266 serves the HTML page and handles the "/record" and "/get_result" endpoints.
- About the Record button: It is there for MANUAL TESTING purpose only.
    - The STM32 will automatically trigger the recording when it detects 
        suspicious motion (using its own logic to check what qualifies as 'suspicious').
- The Mock Mode sections are meant to be used with the Live Server extension 
    in VS Code to simulate the ESP8266 environment on a local machine before
    flashing the code to the actual hardware (ESP8266).
*/

// Grab references to the HTML elements we need to update:
const btn = document.getElementById("recordBtn");
const statusMsg = document.getElementById("statusMsg");
const photoImg = document.getElementById("intruderPhoto");
const photoDiv = document.getElementById("photoContainer");
const sysStateMsg = document.getElementById("sysStateMsg");

// Tracks the last status message so we only update the UI when new data arrives:
let lastResultText = ""; 
let isFirstLoad = true; 
let isImageLoading = false;
const imageRetrieveDelay = 13000; // in ms
const auditLog = document.getElementById("auditLog"); // log video file path

// System health status(es) from the ESP (human readable strings):
const sysOk = "All subsystems online.";

// Mock Mode vars (to use with Live Server extension in VS Code):
const isMockMode = window.location.hostname === "127.0.0.1" || window.location.hostname === "localhost";
let mockCameraState = "No recent events."; // Default starting state

// --- IMAGE LOAD ERROR HANDLING ---
// If the Pi throws a 404 (OpenCV found no face) or any other error, hide the container and show an error:
photoImg.onerror = function() {
    if (!isImageLoading) return; // Ignore fake errors on page load ( e.g. if <img> tag has an empty source (src="") )

    photoDiv.style.display = "none";
    statusMsg.innerHTML += "<br><span style='color:#e74c3c;'><i>OpenCV Alert: No clear face detected in the footage.</i></span>";
};

// If the image successfully loads from the Pi, show the container:
photoImg.onload = function() {
    photoDiv.style.display = "block";
    isImageLoading = false; // Reset flag on success
};

// Mock mode: allow us to manually override a field on the dashboard for testing:
if (isMockMode) { // only works in Mock Mode. A hacker can't use this to mess with the real ESP or WebUI once deployed.
    window.injectMockState = function(healthState, cameraState) {
        if (healthState) {
            mockHealthState = healthState;
            
            // Mirror the real ESP8266 logic: flush event when returning to OK
            if (healthState === sysOk || healthState.includes("online")) {
                mockCameraState = "No recent events."; 
            }
        }
        if (cameraState) {
            mockCameraState = cameraState;
        }
        console.log(`[Mock] Injected Health: ${mockHealthState} | Camera: ${mockCameraState}`);
    };
}

/*
 * FUNCTION: smartFetch
 * Intercepts HTTP requests. If running locally, it returns dummy data so the UI 
 * doesn't crash. If running on the ESP8266, it sends actual network requests.
 */
async function smartFetch(url) {
    if (isMockMode) {
        // Simulates network lag for polling requests:
        await new Promise(r => setTimeout(r, 100)); // in ms

        // Mock responses based on the requested URL:
        if (url === "/get_result") {
            return { text: () => Promise.resolve(mockCameraState) };
        }
        
        // The health endpoint always returns sys ok status in mock mode, simulating a healthy system:
        if (url === "/health") {
            return { text: () => Promise.resolve(mockHealthState) };
        }

        // When the Record button is clicked, we simulate the camera starting to record:
        if (url === "/record") {
            // Simulate the backend receiving the command:
            mockCameraState = "OK: recording 10s -> /mock_storage/video_20260422.mp4"; // similar format to in RPi's Python script
            
            // // Simulate the backend finishing the recording some seconds later:
            // setTimeout(() => {
            //     mockCameraState = "OK: Image Captured (Mock)";
            // }, imageRetrieveDelay); // in ms
            
            return { ok: true };
        }
        return { ok: true };
    }
    
    // Non-mock behavior:
    return fetch(url, { cache: "no-store" }); 
}

// --- POLLING LOGIC ---
/*
 * FUNCTION: updateDashboard
 * Periodically asks the ESP8266 if the STM32 has detected a new intruder.
 * If a success message is found, it automatically fetches and displays the new face.
 */

async function updateDashboard() {
    try {
        // 1. Fetch system health status:
        const healthResp = await smartFetch("/health");
        const healthText = await healthResp.text(); 
        
        sysStateMsg.textContent = "System Status: " + healthText;

        // Color code the system status for better visibility:
        if (healthText.includes(sysOk) || healthText.includes("online")) {
            sysStateMsg.style.color = "#2ecc71"; // Green
        } else {
            sysStateMsg.style.color = "#e74c3c"; // Red
        }

        // 2. Fetch Recording Result:
        const response = await smartFetch("/get_result");
        const resultText = await response.text();

        if (resultText !== lastResultText) {
            lastResultText = resultText;
            
            // 2A. On a fresh page refresh, ignore stale recording data to clear the UI:
            if (isFirstLoad && resultText.toLowerCase().includes("recording")) {
                statusMsg.innerHTML = "<b>Current Event:</b><br>No recent events.";
                auditLog.textContent = ""; 
            } else {
                // 2B. Split the Pi's string if it contains a file path arrow "->":
                let mainStatus = resultText;
                let filePath = "";
                
                if (resultText.includes("->")) {
                    const parts = resultText.split("->");
                    mainStatus = parts[0].trim();
                    filePath = "Saved to: " + parts[1].trim();
                }

                statusMsg.innerHTML = "<b>Current Event:</b><br>" + mainStatus;
                auditLog.textContent = filePath; // Update the audit log text

                // 2C. Hide the photo container if we see a status indicating no recent events (e.g. after a page refresh or when the system returns from an alert/warning state):
                if (mainStatus.includes("No recent events")) {
                    photoDiv.style.display = "none";
                }

                // 2D. If recording triggered, start the wait-and-fetch-image sequence:
                if (mainStatus.toLowerCase().includes("recording")) {
                    statusMsg.innerHTML += "<br><span style='color:#3498db;'><i>Waiting for video and OpenCV processing...</i></span>";
                    photoDiv.style.display = "none";
                    
                    setTimeout(() => {
                        const photoURL = isMockMode ? 
                            "https://picsum.photos/400/300" : 
                            "http://192.168.4.50:5000/latest_face"; 

                        isImageLoading = true; // set flag to ignore onerror events until we know the image is actually loading
                        photoImg.src = photoURL + "?t=" + new Date().getTime();
                        statusMsg.innerHTML = "<b>Current Event:</b><br>" + mainStatus + "<br><span style='color:#2ecc71;'><i>Processing complete.</i></span>";
                    }, imageRetrieveDelay); 
                }
            }
        }

        // 3. Only update the screen if the text actually changed:
        if (resultText !== lastResultText) {
            lastResultText = resultText;
            statusMsg.innerHTML = "<b>Current Event:</b><br>" + resultText;

            // If we see the Pi started recording, trigger the wait:
            if (!isFirstLoad && resultText.toLowerCase().includes("recording")) {
                
                // Append a blue waiting message to the UI:
                statusMsg.innerHTML += "<br><span style='color:#3498db;'><i>Waiting for video and OpenCV processing...</i></span>";
                
                // Hide any old photos while we wait:
                photoDiv.style.display = "none";
                
                // Wait for the specified duration, then fetch the image:
                setTimeout(() => {
                    const photoURL = isMockMode ? 
                        "https://picsum.photos/400/300" : 
                        "http://192.168.4.50:5000/latest_face"; 

                    photoImg.src = photoURL + "?t=" + new Date().getTime();
                    
                    // Remove the waiting text and add a green completion text:
                    statusMsg.innerHTML = "<b>Current Event:</b><br>" + resultText + "<br><span style='color:#2ecc71;'><i>Processing complete.</i></span>";
                }, imageRetrieveDelay); 
            }
        }
        
        isFirstLoad = false; 

    } catch (err) {
        console.warn("Polling failed. Is the ESP8266 reachable?");
        sysStateMsg.textContent = "System Status: OFFLINE";
        sysStateMsg.style.color = "#e74c3c";
    }
}

// Check for new activity every few seconds:
setInterval(updateDashboard, 3000); // in ms


// --- MANUAL RECORDING BUTTON LOGIC ---
/*
 * EVENT LISTENER: Manual Override Button
 * Allows the user to forcefully trigger the camera, bypassing the STM32 motion sensor.
 */
btn.addEventListener("click", async () => {
    // Lock the button:
    btn.disabled = true;
    btn.textContent = "Requesting...";
    btn.className = "btn-default";
    
    try {
        let response = await smartFetch("/record");

        if (!response.ok && !isMockMode) throw new Error("Hardware error");
        
        // Correctly update the tracking variable AND the screen HTML:
        lastResultText = "Manual recording triggered..."; 
        statusMsg.innerHTML = "<b>Current Event:</b><br>" + lastResultText;           
        
    } catch (err) {
        btn.textContent = "ERROR";
        btn.className = "btn-error";
        statusMsg.innerHTML = "<b>Current Event:</b><br>Connection failed.";
    } finally {
        setTimeout(() => {
            btn.disabled = false;
            btn.textContent = "Record";
            btn.className = "btn-default";
        }, 5000); // in ms
    }
});

