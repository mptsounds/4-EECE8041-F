"""
------------------------------------------------------------
Project Name : EmbedGuard (Building Security System)
Module Name  : Camera Server with Face Detection
Student Name : Rojan Joy
Student ID   : 9053171
Description  :
This program runs on Raspberry Pi 5.
It records video when triggered and detects the best face
from the recorded video. It also provides API endpoints
to access the latest detected face image.

Functions:
- Record 10-second video
- Detect face using OpenCV
- Save best face image
- Send image via HTTP

------------------------------------------------------------
"""

# Import required libraries
from flask import Flask, request, send_file   # Flask for web server
import subprocess                             # To run camera commands
from datetime import datetime                 # For timestamp
import os                                     # File handling
import threading                              # Background processing
import cv2                                    # OpenCV for face detection

from flask_cors import CORS # importing this allows RPi to share the image link with other devices connecting to same network

# Create Flask app
app = Flask(__name__)

CORS(app) # utilize CORS lib

# Folder to store recordings
SAVE_DIR = os.path.expanduser("~/cam_recordings")   # Save path in home directory
os.makedirs(SAVE_DIR, exist_ok=True)                # Create folder if not exists

# Variable to store latest detected face file path
LATEST_FACE_FILE = None

# Path for Haarcascade model (face detection)
CASCADE_PATH = "/usr/share/opencv4/haarcascades/haarcascade_frontalface_default.xml"

# Load face detection model
FACE_CASCADE = cv2.CascadeClassifier(CASCADE_PATH)


def process_video_for_face(video_path, ts):
    """
    This function:
    - Opens recorded video
    - Detects faces
    - Selects best face (largest + sharpest)
    - Saves face image
    """

    global LATEST_FACE_FILE   # Use global variable

    # Check if video exists
    if not os.path.exists(video_path):
        print("[FACE] Video not found:", video_path)
        return

    # Check if cascade loaded correctly
    if FACE_CASCADE.empty():
        print("[FACE] Cascade file not loaded:", CASCADE_PATH)
        return

    # Open video file
    cap = cv2.VideoCapture(video_path)

    # Check if video opened
    if not cap.isOpened():
        print("[FACE] Cannot open video:", video_path)
        return

    best_score = -1        # Best face score
    best_face = None       # Best face image
    best_frame = None      # Full frame of best face
    frame_id = 0           # Frame counter

    # Loop through video frames
    while True:
        ret, frame = cap.read()    # Read frame
        if not ret:
            break                 # Stop if no frame

        frame_id += 1             # Increase frame count

        # Process only every 3rd frame (reduce CPU load)
        if frame_id % 3 != 0:
            continue

        try:
            # Convert frame to grayscale
            gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
        except Exception as e:
            print("[FACE] Gray conversion error:", e)
            continue

        # Detect faces in frame
        faces = FACE_CASCADE.detectMultiScale(
            gray,
            scaleFactor=1.1,
            minNeighbors=5,
            minSize=(60, 60)
        )

        # Loop through detected faces
        for (x, y, w, h) in faces:

            # Extract face region
            face = frame[y:y + h, x:x + w]

            if face is None or face.size == 0:
                continue

            try:
                # Convert face to grayscale
                face_gray = cv2.cvtColor(face, cv2.COLOR_BGR2GRAY)

                # Calculate sharpness using Laplacian
                sharpness = cv2.Laplacian(face_gray, cv2.CV_64F).var()

            except Exception as e:
                print("[FACE] Face scoring error:", e)
                sharpness = 0

            # Calculate score (bigger + sharper = better)
            score = (w * h) + (sharpness * 20)

            # Update best face if score is higher
            if score > best_score:
                best_score = score
                best_face = face.copy()
                best_frame = frame.copy()

    # Release video
    cap.release()

    # If a face was detected
    if best_face is not None:

        # File names
        face_file = os.path.join(SAVE_DIR, f"face_{ts}.jpg")
        frame_file = os.path.join(SAVE_DIR, f"frame_{ts}.jpg")

        # Save face image
        ok1 = cv2.imwrite(face_file, best_face)

        # Save full frame image
        ok2 = cv2.imwrite(frame_file, best_frame)

        # Update latest face path
        if ok1:
            LATEST_FACE_FILE = face_file
            print("[FACE] Best face saved:", face_file)
        else:
            print("[FACE] Failed to save best face")

        if ok2:
            print("[FACE] Best frame saved:", frame_file)
        else:
            print("[FACE] Failed to save frame")

    else:
        print("[FACE] No face detected in video")


def record_bg(filename, ts):
    """
    This function:
    - Records video for 10 seconds
    - Calls face detection after recording
    """

    ms = "10000"   # 10 seconds (in milliseconds)

    # Command to record video using Raspberry Pi camera
    cmd = [
        "rpicam-vid",
        "-t", ms,
        "--framerate", "30",
        "--width", "1280",
        "--height", "720",
        "--codec", "h264",
        "-o", filename
    ]

    print("[REC] Start:", " ".join(cmd))

    try:
        # Start recording
        p = subprocess.Popen(cmd)

        # Wait until recording completes
        p.wait()

        print("[REC] Done:", filename)

        # Process video for face detection
        process_video_for_face(filename, ts)

    except Exception as e:
        print("[ERROR] record_bg:", e)


@app.get("/record")
def record():
    """
    API Endpoint:
    - Starts video recording
    - Runs in background
    """

    # Generate timestamp
    ts = datetime.now().strftime("%Y%m%d_%H%M%S")

    # Create file name
    filename = os.path.join(SAVE_DIR, f"video_{ts}.mp4")

    # Start background thread for recording
    threading.Thread(
        target=record_bg,
        args=(filename, ts),
        daemon=True
    ).start()

    # Send response
    return f"OK: recording 10s -> {filename}\n"


@app.get("/latest_face")
def latest_face():
    """
    API Endpoint:
    - Returns latest detected face image
    """

    global LATEST_FACE_FILE

    # Check if face exists
    if LATEST_FACE_FILE is None:
        return "ERR: no face image available\n", 404

    if not os.path.exists(LATEST_FACE_FILE):
        return "ERR: saved face file not found\n", 404

    # Send image file
    return send_file(LATEST_FACE_FILE, mimetype="image/jpeg")


@app.get("/snap")
def snap():
    """
    API Endpoint:
    - Capture single image from camera
    """

    ts = datetime.now().strftime("%Y%m%d_%H%M%S")

    filename = os.path.join(SAVE_DIR, f"img_{ts}.jpg")

    # Run capture command
    subprocess.run([
        "rpicam-still",
        "-o", filename
    ], check=False)

    return f"OK: snap -> {filename}\n"


@app.get("/ping")
def ping():
    """
    API Endpoint:
    - Check if server is running
    """

    return "OK: Pi camera server alive\n"


# Start Flask server
if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)