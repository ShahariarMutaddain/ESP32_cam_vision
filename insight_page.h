#pragma once

static constexpr char kInSightPage[] = R"INSIGHT_PAGE(<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#b80f2e">
  <title>InSight by Team R.E.D.</title>
  <style>
    :root {
      color-scheme: light;
      --bg: #f6f3ec;
      --panel: #fffdf8;
      --text: #0c0b0b;
      --muted: #625d58;
      --line: #d8d1c6;
      --red: #b80f2e;
    }
    :root[data-theme="dark"] {
      color-scheme: dark;
      --bg: #000;
      --panel: #0d0c0c;
      --text: #f6f3ec;
      --muted: #a19b94;
      --line: #2b2727;
      --red: #dc143c;
    }
    * { box-sizing: border-box; }
    body {
      min-height: 100vh;
      margin: 0;
      background: var(--bg);
      color: var(--text);
      font: 16px/1.5 system-ui, sans-serif;
    }
    header {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 16px;
      padding: 14px max(18px, calc((100vw - 980px) / 2));
      background: var(--panel);
      border-bottom: 2px solid var(--red);
    }
    header strong { font-size: 1.4rem; letter-spacing: .08em; }
    header span, .muted, #frameStatus { color: var(--muted); }
    main { width: min(100% - 32px, 980px); margin: 34px auto; }
    main, header { position: relative; z-index: 1; }
    nav { display: flex; flex-wrap: wrap; gap: 8px; }
    nav a, button {
      padding: 9px 14px;
      border: 1px solid var(--line);
      border-radius: 4px;
      background: var(--panel);
      color: var(--text);
      font: inherit;
      text-decoration: none;
      cursor: pointer;
      transition: transform .2s, border-color .2s, box-shadow .2s;
    }
    button:hover, nav a:hover, .main:hover { transform: translateY(-2px); box-shadow: 0 6px 16px #dc143c40; }
    nav a[aria-current="page"], button.main {
      border-color: var(--red);
      background: var(--red);
      color: white;
    }
    a.main { padding: 9px 14px; border-radius: 4px; background: var(--red); color: white; text-decoration: none; }
    button:disabled { cursor: wait; opacity: .65; }
    button:focus-visible, a:focus-visible { outline: 2px solid var(--red); outline-offset: 2px; }
    h1 { margin: 32px 0 12px; color: var(--red); font-size: clamp(2.2rem, 8vw, 4rem); line-height: 1.1; }
    h2 { margin: 0 0 12px; }
    section { margin-top: 28px; }
    .instructions, .camera {
      max-width: 560px;
      padding: 18px;
      border: 1px solid var(--line);
      background: var(--panel);
    }
    .instructions li { margin: 8px 0; }
    code { padding: 2px 5px; background: var(--bg); }
    .camera { width: min(100%, 560px); padding: 0; }
    .camera-bar { display: flex; align-items: center; justify-content: space-between; gap: 10px; padding: 10px 12px; }
    canvas { display: block; width: 100%; aspect-ratio: 4 / 3; background: #000; }
    #frameStatus { min-height: 1.5em; padding: 0 12px; }
    .actions { display: flex; flex-wrap: wrap; gap: 8px; padding: 0 12px 12px; }
    .notice { padding: 12px 14px; border-left: 4px solid var(--red); background: var(--panel); }
    .detection-panel { padding: 12px; border-top: 1px solid var(--line); }
    .detection-heading { display: flex; justify-content: space-between; gap: 10px; }
    .detection-heading span, .detector-note { color: var(--muted); font-size: .9rem; }
    #objectStatus { min-height: 1.5em; margin: 8px 0; }
    #detectionList { min-height: 1.5em; margin: 0; font-weight: 600; }
    .detector-note { margin: 10px 0 0; }
    .instructions, .camera { animation: rise .6s ease-out backwards; }
    .hud {
      position: fixed;
      z-index: 0;
      top: 54%;
      right: 3vw;
      width: min(44vw, 440px);
      aspect-ratio: 1;
      overflow: hidden;
      border: 1px solid var(--line);
      border-radius: 50%;
      opacity: .14;
      pointer-events: none;
      transform: translateY(-50%);
      background: linear-gradient(var(--line) 1px, transparent 1px) 0 0/24px 24px,
        linear-gradient(90deg, var(--line) 1px, transparent 1px) 0 0/24px 24px;
    }
    .hud::before, .hud::after, .hud-ring {
      position: absolute;
      content: "";
      inset: 5%;
      border: 2px dashed var(--red);
      border-radius: 50%;
      animation: spin 30s linear infinite;
    }
    .hud::after {
      inset: 12%;
      border: 3px solid transparent;
      border-top-color: var(--red);
      border-bottom-color: var(--red);
      animation-duration: 6s;
      animation-direction: reverse;
    }
    .hud-ring { inset: 24%; border-style: dotted; animation-duration: 18s; }
    .hud-scan {
      position: absolute;
      z-index: 1;
      top: 5%;
      left: 8%;
      width: 84%;
      height: 2px;
      background: var(--red);
      box-shadow: 0 0 16px 4px #dc143c99;
      animation: scan 3.5s ease-in-out infinite alternate;
    }
    .hud-dot {
      position: absolute;
      z-index: 1;
      width: 10px;
      height: 10px;
      border-radius: 50%;
      background: var(--red);
      animation: pulse 2s ease-in-out infinite;
    }
    .hud-dot.one { top: 32%; left: 28%; }
    .hud-dot.two { right: 24%; bottom: 30%; animation-delay: .6s; }
    @keyframes rise { from { opacity: 0; transform: translateY(18px); } }
    @keyframes spin { to { transform: rotate(360deg); } }
    @keyframes scan { to { top: calc(95% - 2px); } }
    @keyframes pulse { 50% { opacity: .35; transform: scale(.65); } }
    [hidden] { display: none !important; }
    @media (max-width: 560px) {
      header { padding: 12px 16px; }
      main { margin-top: 22px; }
      .hud { width: min(72vw, 300px); right: -14vw; top: 46%; }
    }
    @media (prefers-reduced-motion: reduce) {
      *, *::before, *::after { animation: none !important; transition: none !important; }
    }
  </style>
</head>
<body>
  <div class="hud" aria-hidden="true">
    <div class="hud-ring"></div>
    <div class="hud-scan"></div>
    <span class="hud-dot one"></span>
    <span class="hud-dot two"></span>
  </div>
  <header>
    <div><strong>InSight</strong><br><span>by Team R.E.D.</span></div>
    <button id="theme" type="button">Switch theme</button>
  </header>
  <main>
    <nav aria-label="Main navigation">
      <a href="#home">Home</a>
      <a href="#feeds">Live feed</a>
    </nav>
    <section id="home">
      <h1>Camera feed</h1>
      <p>View the ESP32-S3 N16R8 camera directly, without a router or internet connection.</p>
      <div class="instructions">
        <h2>Connect to the camera</h2>
        <ol>
          <li>Power on the ESP32 camera and wait for its status LED to turn green.</li>
          <li>Connect your laptop to the ESP32 Wi-Fi network <code>esp32s3cam</code>. It is open and has no password.</li>
          <li>Open <code>http://192.168.4.1/#feeds</code> in your browser.</li>
          <li>For a forward view, mount the camera firmly at the front and angle it slightly downward (about 10-15 degrees). Keep the area immediately ahead in the lower part of the image.</li>
        </ol>
        <p class="notice">The ESP32 runs a COCO object detector locally. It recognizes common classes such as people, cars, buses, bicycles, and traffic lights. This is not a distance sensor or a safety system.</p>
      </div>
      <p><a class="main" href="#feeds">Open live feed</a></p>
    </section>
    <section id="feeds" hidden>
      <h1>Live feed</h1>
      <p id="connection" role="status" class="muted">Checking camera...</p>
      <p><a id="openCameraPage" href="http://192.168.4.1/#feeds" hidden>Open the ESP32 camera page</a></p>
      <div class="camera">
        <div class="camera-bar"><strong>ESP32-S3 · color</strong><span id="fps" class="muted">-- fps view</span></div>
        <canvas id="frame" width="320" height="240" aria-label="Color camera feed with COCO object detection boxes"></canvas>
        <p id="frameStatus" role="status">Waiting for the camera...</p>
        <div class="detection-panel" aria-label="On-device object detection">
          <div class="detection-heading"><strong>On-device COCO detection</strong><span id="detectionInfo">Loading model...</span></div>
          <p id="objectStatus" role="status">Loading the YOLO11n model on the ESP32...</p>
          <p id="detectionList">No detections yet.</p>
          <p class="detector-note">Detection boxes refresh as the ESP32 completes each inference; the color preview runs separately. The model recognizes 80 COCO classes at 15% confidence or higher, so lower-confidence detections may include false positives. It cannot measure distance or guarantee obstacle avoidance.</p>
        </div>
        <div class="actions">
          <button id="cameraToggle" class="main" type="button" disabled>Checking camera...</button>
          <button id="snapshot" type="button" disabled>Save snapshot</button>
        </div>
      </div>
    </section>
  </main>
  <script>
    const $ = selector => document.querySelector(selector);
    const FRAME_POLL_MS = 50;
    const DETECTION_POLL_MS = 100;
    const root = document.documentElement;
    const connection = $('#connection');
    const frameStatus = $('#frameStatus');
    const cameraToggle = $('#cameraToggle');
    const snapshot = $('#snapshot');
    const canvas = $('#frame');
    const context = canvas.getContext('2d');
    const objectStatus = $('#objectStatus');
    const detectionInfo = $('#detectionInfo');
    const detectionList = $('#detectionList');
    const COCO_CLASSES = [
      'person', 'bicycle', 'car', 'motorcycle', 'airplane', 'bus', 'train', 'truck',
      'boat', 'traffic light', 'fire hydrant', 'stop sign', 'parking meter', 'bench',
      'bird', 'cat', 'dog', 'horse', 'sheep', 'cow', 'elephant', 'bear', 'zebra',
      'giraffe', 'backpack', 'umbrella', 'handbag', 'tie', 'suitcase', 'frisbee',
      'skis', 'snowboard', 'sports ball', 'kite', 'baseball bat', 'baseball glove',
      'skateboard', 'surfboard', 'tennis racket', 'bottle', 'wine glass', 'cup', 'fork',
      'knife', 'spoon', 'bowl', 'banana', 'apple', 'sandwich', 'orange', 'broccoli',
      'carrot', 'hot dog', 'pizza', 'donut', 'cake', 'chair', 'couch', 'potted plant',
      'bed', 'dining table', 'toilet', 'tv', 'laptop', 'mouse', 'remote', 'keyboard',
      'cell phone', 'microwave', 'oven', 'toaster', 'sink', 'refrigerator', 'book',
      'clock', 'vase', 'scissors', 'teddy bear', 'hair drier', 'toothbrush'
    ];
    let cameraOn = null;
    let polling = false;
    let cameraRequestPending = false;
    let frameBusy = false;
    let retryDelay = 0;
    let lastFrameAt = 0;
    let lastFrameId = -1;
    let fpsWindowStart = 0;
    let fpsFrameCount = 0;
    let lastDetectionSequence = -1;
    let cameraCaptureFps = 0;
    let detections = [];

    function drawDetections() {
      const sourceWidth = Number(detectionData.width) || canvas.width;
      const sourceHeight = Number(detectionData.height) || canvas.height;
      const scaleX = canvas.width / sourceWidth;
      const scaleY = canvas.height / sourceHeight;
      context.save();
      context.lineWidth = Math.max(2, canvas.width / 160);
      context.font = 'bold ' + Math.max(11, canvas.width / 28) + 'px system-ui, sans-serif';
      detections.forEach(detection => {
        if (!Array.isArray(detection.box) || detection.box.length < 4) return;
        const [left, top, right, bottom] = detection.box;
        const x = left * scaleX;
        const y = top * scaleY;
        const width = (right - left) * scaleX;
        const height = (bottom - top) * scaleY;
        const color = 'hsl(' + ((detection.class * 47) % 360) + ' 90% 48%)';
        const label = (COCO_CLASSES[detection.class] || 'object') + ' ' +
          Math.round(detection.score * 100) + '%';
        const labelWidth = context.measureText(label).width + 8;
        const labelY = Math.max(0, y - 20);
        context.strokeStyle = color;
        context.fillStyle = color;
        context.strokeRect(x, y, width, height);
        context.fillRect(x, labelY, labelWidth, 20);
        context.fillStyle = '#fff';
        context.fillText(label, x + 4, labelY + 15);
      });
      context.restore();
    }

    let detectionData = { width: 320, height: 240 };

    function updateDetectionLabels(data) {
      detectionData = data;
      detections = Array.isArray(data.detections) ? data.detections : [];
      if (!data.ready) {
        objectStatus.textContent = data.error || 'Loading the YOLO11n model on the ESP32...';
        detectionInfo.textContent = 'Model loading';
        detectionList.textContent = 'No detections yet.';
        return;
      }

      if (data.seq !== lastDetectionSequence) {
        lastDetectionSequence = data.seq;
        objectStatus.textContent = detections.length
          ? 'Found ' + detections.length + ' COCO object' + (detections.length === 1 ? '' : 's') + '.'
          : 'No COCO objects recognized in the latest inference.';
        detectionList.textContent = detections.map(detection =>
          (COCO_CLASSES[detection.class] || 'object') + ' ' +
          Math.round(detection.score * 100) + '%'
        ).join(' · ') || 'No detections.';
      }
      detectionInfo.textContent = 'YOLO11n · ' + data.inferenceMs + ' ms / scan';
    }

    try {
      root.dataset.theme = localStorage.theme || 'light';
    } catch (error) {
      root.dataset.theme = 'light';
    }
    $('#theme').addEventListener('click', () => {
      root.dataset.theme = root.dataset.theme === 'dark' ? 'light' : 'dark';
      try { localStorage.theme = root.dataset.theme; } catch (error) {}
    });

    function showPage() {
      const feeds = location.hash === '#feeds';
      $('#home').hidden = feeds;
      $('#feeds').hidden = !feeds;
      document.querySelectorAll('nav a').forEach(link => {
        if (link.hash === (feeds ? '#feeds' : '#home')) {
          link.setAttribute('aria-current', 'page');
        } else {
          link.removeAttribute('aria-current');
        }
      });
      syncPolling();
      refreshStatus();
    }

    function syncPolling() {
      const shouldPoll = location.hash === '#feeds' && cameraOn === true;
      if (shouldPoll && !polling) {
        polling = true;
        fpsWindowStart = performance.now();
        fpsFrameCount = 0;
        captureFrame();
        pollDetections();
      } else if (!shouldPoll) {
        polling = false;
      }
    }

    function updateControls() {
      cameraToggle.disabled = cameraOn === null || cameraRequestPending;
      cameraToggle.textContent = cameraOn === null ? 'Checking camera...'
        : cameraRequestPending ? 'Updating camera...'
        : cameraOn ? 'Turn camera off' : 'Turn camera on';
      snapshot.disabled = lastFrameAt === 0;
    }

    async function refreshStatus() {
      try {
        const response = await fetch('/api/status', { cache: 'no-store' });
        if (!response.ok) throw new Error('HTTP ' + response.status);
        const status = await response.json();
        $('#openCameraPage').hidden = true;
        cameraOn = status.cameraOn === true && status.cameraReady === true;
        cameraCaptureFps = Number(status.captureFps) || 0;
        connection.textContent = cameraOn
          ? 'Camera ready · ' + status.ssid + ' · http://' + status.ip +
            (status.detectorReady ? '' : ' · loading object detector')
          : 'Hotspot ready · camera is off. Turn it on here or send C in Serial Monitor.';
        if (!status.cameraReady && status.cameraOn) {
          connection.textContent = 'Camera is not ready. Check the Serial Monitor for the camera error.';
        }
        updateControls();
        syncPolling();
      } catch (error) {
        cameraOn = null;
        const localPage = location.protocol === 'file:' ||
          location.hostname === 'localhost' || location.hostname === '127.0.0.1';
        connection.textContent = localPage
          ? 'This local copy cannot receive the feed. Connect to esp32s3cam, then open the ESP32 camera page.'
          : 'Cannot reach the ESP32. Connect to the esp32s3cam Wi-Fi network.';
        $('#openCameraPage').hidden = !localPage;
        frameStatus.textContent = error.message;
        updateControls();
        syncPolling();
      }
    }

    async function captureFrame() {
      if (!polling || frameBusy || cameraOn !== true) return;
      frameBusy = true;
      try {
        const response = await fetch('/api/frame?t=' + Date.now(), { cache: 'no-store' });
        if (!response.ok) throw new Error('Camera capture returned HTTP ' + response.status);
        const bitmap = await createImageBitmap(await response.blob());
        if (polling) {
          if (canvas.width !== bitmap.width || canvas.height !== bitmap.height) {
            canvas.width = bitmap.width;
            canvas.height = bitmap.height;
          }
          context.drawImage(bitmap, 0, 0);
          drawDetections();
          const now = performance.now();
          lastFrameAt = now;
          const frameId = Number(response.headers.get('X-Frame-Id'));
          if (Number.isFinite(frameId) && frameId !== lastFrameId) {
            lastFrameId = frameId;
            fpsFrameCount++;
          }
          const fpsElapsed = now - fpsWindowStart;
          if (fpsElapsed >= 1000) {
            $('#fps').textContent = (fpsFrameCount * 1000 / fpsElapsed).toFixed(1) + ' fps view';
            fpsFrameCount = 0;
            fpsWindowStart = now;
          }
          retryDelay = 0;
          frameStatus.textContent = bitmap.width + '×' + bitmap.height +
            ' live · sensor ' + cameraCaptureFps.toFixed(1) + ' fps';
          updateControls();
        }
        bitmap.close();
      } catch (error) {
        retryDelay = 500;
        if (polling) frameStatus.textContent = error.message + ' · retrying';
      } finally {
        frameBusy = false;
        if (polling) {
          setTimeout(captureFrame, Math.max(retryDelay, FRAME_POLL_MS));
        }
      }
    }

    async function pollDetections() {
      if (!polling || cameraOn !== true) return;
      try {
        const response = await fetch('/api/detections?t=' + Date.now(), { cache: 'no-store' });
        if (!response.ok) throw new Error('Detection request returned HTTP ' + response.status);
        updateDetectionLabels(await response.json());
      } catch (error) {
        objectStatus.textContent = error.message + ' · retrying';
      } finally {
        if (polling) setTimeout(pollDetections, DETECTION_POLL_MS);
      }
    }

    cameraToggle.addEventListener('click', async () => {
      if (cameraOn === null || cameraRequestPending) return;
      cameraRequestPending = true;
      updateControls();
      try {
        const state = cameraOn ? 'off' : 'on';
        const response = await fetch('/api/camera', {
          method: 'POST',
          headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
          body: 'state=' + state
        });
        const result = await response.json();
        if (!response.ok || !result.ok) throw new Error('Camera could not be turned ' + state);
        frameStatus.textContent = state === 'on' ? 'Camera turned on.' : 'Camera turned off.';
        await refreshStatus();
      } catch (error) {
        connection.textContent = error.message;
      } finally {
        cameraRequestPending = false;
        updateControls();
        syncPolling();
      }
    });

    snapshot.addEventListener('click', () => {
      const link = document.createElement('a');
      link.href = canvas.toDataURL('image/png');
      link.download = 'insight-snapshot.png';
      link.click();
    });

    addEventListener('hashchange', showPage);
    showPage();
    setInterval(refreshStatus, 2000);
  </script>
</body>
</html>
)INSIGHT_PAGE";
