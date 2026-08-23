(() => {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const clamp = (value, min = -1, max = 1) => Math.max(min, Math.min(max, value));
  const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
  const degrees = (radians) => radians * 180 / Math.PI;

  const ui = {
    connectionChip: $("connectionChip"), connectionText: $("connectionText"), secureWarning: $("secureWarning"), obstacleWarning: $("obstacleWarning"), obstacleWarningText: $("obstacleWarningText"),
    tiltModeButton: $("tiltModeButton"), manualModeButton: $("manualModeButton"), tiltPanel: $("tiltPanel"), manualPanel: $("manualPanel"),
    sensorButton: $("sensorButton"), calibrateButton: $("calibrateButton"), sensorHint: $("sensorHint"), motionDot: $("motionDot"),
    joystick: $("joystick"), joystickKnob: $("joystickKnob"), armButton: $("armButton"), armText: $("armText"), armIcon: $("armIcon"), stopButton: $("stopButton"),
    throttleValue: $("throttleValue"), steeringValue: $("steeringValue"), throttleBar: $("throttleBar"), steeringBar: $("steeringBar"),
    leftPwm: $("leftPwm"), rightPwm: $("rightPwm"), leftMotorBar: $("leftMotorBar"), rightMotorBar: $("rightMotorBar"), leftDirection: $("leftDirection"), rightDirection: $("rightDirection"),
    pitchValue: $("pitchValue"), rollValue: $("rollValue"), gyroValue: $("gyroValue"), accelValue: $("accelValue"), latencyValue: $("latencyValue"), commandAgeValue: $("commandAgeValue"), clientsValue: $("clientsValue"), driverValue: $("driverValue"), frontDistanceValue: $("frontDistanceValue"), forwardStateValue: $("forwardStateValue"), ultrasonicStateValue: $("ultrasonicStateValue"), sensorAgeValue: $("sensorAgeValue"), watchdogBadge: $("watchdogBadge"),
    speedSlider: $("speedSlider"), speedOutput: $("speedOutput"), tiltSlider: $("tiltSlider"), tiltOutput: $("tiltOutput"), steeringSlider: $("steeringSlider"), steeringOutput: $("steeringOutput"), deadzoneSlider: $("deadzoneSlider"), deadzoneOutput: $("deadzoneOutput"), smoothingSlider: $("smoothingSlider"), smoothingOutput: $("smoothingOutput"), invertThrottle: $("invertThrottle"), invertSteering: $("invertSteering"),
    activityDot: $("activityDot"), activityText: $("activityText")
  };

  const state = {
    socket: null,
    reconnectDelay: 500,
    connected: false,
    clientId: null,
    armed: false,
    claimPending: false,
    mode: "tilt",
    sequence: 0,
    watchdogMs: 600,
    lastTelemetryAt: 0,
    lastStopSentAt: 0,
    wakeLock: null,
    sensors: {
      listenersInstalled: false,
      permission: "unknown",
      orientationValid: false,
      motionValid: false,
      pitch: 0,
      roll: 0,
      accelPitch: 0,
      accelRoll: 0,
      gyroPitchRate: 0,
      gyroRollRate: 0,
      acceleration: 0,
      lastAt: 0,
      neutralPitch: 0,
      neutralRoll: 0,
      calibrated: false
    },
    manual: { throttle: 0, steering: 0, activePointer: null },
    command: { throttle: 0, steering: 0 },
    target: { throttle: 0, steering: 0 },
    settings: {
      maxSpeed: 0.65,
      maxTilt: 28,
      steeringSensitivity: 1,
      deadzone: 0.07,
      smoothing: 0.45,
      invertThrottle: false,
      invertSteering: false
    }
  };

  function setActivity(text, level = "neutral") {
    ui.activityText.textContent = text;
    ui.activityDot.className = `activity-dot ${level === "good" ? "good" : level === "bad" ? "bad" : ""}`;
  }

  function setConnected(connected) {
    state.connected = connected;
    ui.connectionChip.className = `status-chip ${connected ? "online" : "offline"}`;
    ui.connectionText.textContent = connected ? "Connected" : "Disconnected";
    if (!connected) disarm("WebSocket disconnected");
  }

  function webSocketUrl() {
    const protocol = location.protocol === "https:" ? "wss:" : "ws:";
    return `${protocol}//${location.host}/ws`;
  }

  function connect() {
    if (state.socket && [WebSocket.OPEN, WebSocket.CONNECTING].includes(state.socket.readyState)) return;
    setActivity("Opening WebSocket…");
    const socket = new WebSocket(webSocketUrl());
    state.socket = socket;

    socket.addEventListener("open", () => {
      state.reconnectDelay = 500;
      setConnected(true);
      setActivity("Control link ready", "good");
      sendJson({ type: "identify", name: navigator.userAgent.slice(0, 96) });
    });

    socket.addEventListener("message", (event) => {
      let message;
      try { message = JSON.parse(event.data); } catch { return; }
      if (message.type === "hello") {
        state.clientId = message.clientId;
        if (Number.isFinite(message.watchdogMs)) state.watchdogMs = message.watchdogMs;
      } else if (message.type === "controlGranted") {
        if (!state.claimPending) {
          sendJson({ type: "release" });
          return;
        }
        state.claimPending = false;
        state.armed = true;
        ui.armButton.classList.add("armed");
        ui.armText.textContent = "CONTROL ARMED";
        ui.armIcon.textContent = "●";
        setActivity("Exclusive control granted", "good");
        requestWakeLock();
        navigator.vibrate?.(35);
      } else if (message.type === "controlDenied") {
        state.claimPending = false;
        state.armed = false;
        ui.armButton.classList.remove("armed");
        ui.armText.textContent = "ARM CONTROL";
        ui.armIcon.textContent = "○";
        setActivity("Another phone currently owns control", "bad");
      } else if (message.type === "controlRevoked") {
        if (message.clientId === state.clientId) {
          const reason = message.reason === "watchdog"
            ? "Controller lease expired; control stopped"
            : "Emergency stop activated";
          disarm(reason, false);
        }
      } else if (message.type === "telemetry") {
        state.lastTelemetryAt = performance.now();
        renderTelemetry(message);
      } else if (message.type === "pong" && Number.isFinite(message.clientTime)) {
        ui.latencyValue.textContent = `${Math.max(0, performance.now() - message.clientTime).toFixed(0)} ms`;
      }
    });

    socket.addEventListener("close", () => {
      if (state.socket === socket) state.socket = null;
      setConnected(false);
      setActivity("Connection lost; retrying", "bad");
      window.setTimeout(connect, state.reconnectDelay);
      state.reconnectDelay = Math.min(5000, state.reconnectDelay * 1.7);
    });

    socket.addEventListener("error", () => socket.close());
  }

  function sendJson(payload) {
    if (!state.socket || state.socket.readyState !== WebSocket.OPEN) return false;
    state.socket.send(JSON.stringify(payload));
    return true;
  }

  function sendStop(force = false) {
    const now = performance.now();
    if (!force && now - state.lastStopSentAt < 180) return;
    state.lastStopSentAt = now;
    sendJson({ type: "stop" });
  }

  function screenAngle() {
    let angle = screen.orientation?.angle;
    if (!Number.isFinite(angle)) angle = window.orientation || 0;
    angle = ((angle % 360) + 360) % 360;
    return angle;
  }

  function remapAxes(primary, secondary) {
    const angle = screenAngle();
    if (angle === 90) return { pitch: -secondary, roll: primary };
    if (angle === 270) return { pitch: secondary, roll: -primary };
    if (angle === 180) return { pitch: -primary, roll: -secondary };
    return { pitch: primary, roll: secondary };
  }

  function installSensorListeners() {
    if (state.sensors.listenersInstalled) return;
    state.sensors.listenersInstalled = true;

    window.addEventListener("deviceorientation", (event) => {
      if (!Number.isFinite(event.beta) || !Number.isFinite(event.gamma)) return;
      const mapped = remapAxes(event.beta, event.gamma);
      state.sensors.pitch = mapped.pitch;
      state.sensors.roll = mapped.roll;
      state.sensors.orientationValid = true;
      state.sensors.lastAt = performance.now();
    }, true);

    window.addEventListener("devicemotion", (event) => {
      const gravity = event.accelerationIncludingGravity;
      if (gravity && [gravity.x, gravity.y, gravity.z].every(Number.isFinite)) {
        const x = gravity.x, y = gravity.y, z = gravity.z;
        const rawPitch = degrees(Math.atan2(-y, Math.sqrt(x * x + z * z)));
        const rawRoll = degrees(Math.atan2(x, z || 0.0001));
        const mapped = remapAxes(rawPitch, rawRoll);
        const alpha = 0.18;
        state.sensors.accelPitch += alpha * (mapped.pitch - state.sensors.accelPitch);
        state.sensors.accelRoll += alpha * (mapped.roll - state.sensors.accelRoll);
        state.sensors.acceleration = Math.sqrt(x * x + y * y + z * z);
        state.sensors.motionValid = true;
        state.sensors.lastAt = performance.now();
      }

      const rotation = event.rotationRate;
      if (rotation) {
        const beta = Number.isFinite(rotation.beta) ? rotation.beta : 0;
        const gamma = Number.isFinite(rotation.gamma) ? rotation.gamma : 0;
        const mappedRate = remapAxes(beta, gamma);
        state.sensors.gyroPitchRate = mappedRate.pitch;
        state.sensors.gyroRollRate = mappedRate.roll;
      }
    }, true);
  }

  async function requestSensorAccess() {
    installSensorListeners();
    try {
      const requests = [];
      if (typeof DeviceMotionEvent !== "undefined" && typeof DeviceMotionEvent.requestPermission === "function") {
        requests.push(DeviceMotionEvent.requestPermission());
      }
      if (typeof DeviceOrientationEvent !== "undefined" && typeof DeviceOrientationEvent.requestPermission === "function") {
        requests.push(DeviceOrientationEvent.requestPermission());
      }
      if (requests.length) {
        const results = await Promise.all(requests);
        if (results.some((value) => value !== "granted")) throw new Error("Motion permission was denied");
      }
      state.sensors.permission = "granted";
      ui.sensorButton.textContent = "Sensors enabled";
      ui.sensorHint.textContent = "Move the phone to confirm live pitch and roll values, then calibrate.";
      setActivity("Motion sensors enabled", "good");
    } catch (error) {
      state.sensors.permission = "denied";
      ui.sensorHint.textContent = `${error.message}. Use joystick mode or enable motion access in browser settings.`;
      setActivity("Motion permission unavailable", "bad");
    }
  }

  function fusedSensorValues() {
    const sensors = state.sensors;
    let pitch = sensors.orientationValid ? sensors.pitch : sensors.accelPitch;
    let roll = sensors.orientationValid ? sensors.roll : sensors.accelRoll;
    if (sensors.orientationValid && sensors.motionValid) {
      pitch = 0.84 * sensors.pitch + 0.16 * sensors.accelPitch;
      roll = 0.84 * sensors.roll + 0.16 * sensors.accelRoll;
    }
    pitch += clamp(sensors.gyroPitchRate * 0.012, -3, 3);
    roll += clamp(sensors.gyroRollRate * 0.012, -3, 3);
    return { pitch, roll };
  }

  function sensorsFresh() {
    return performance.now() - state.sensors.lastAt < 650 && (state.sensors.orientationValid || state.sensors.motionValid);
  }

  async function calibrate() {
    if (!sensorsFresh()) {
      ui.sensorHint.textContent = "No recent sensor samples. Enable sensors and move the phone slightly.";
      return;
    }
    ui.calibrateButton.disabled = true;
    ui.calibrateButton.textContent = "Hold still…";
    const samples = [];
    for (let i = 0; i < 36; i += 1) {
      if (sensorsFresh()) samples.push(fusedSensorValues());
      await sleep(20);
    }
    if (samples.length < 10) {
      ui.sensorHint.textContent = "Calibration failed because sensor updates stopped.";
    } else {
      state.sensors.neutralPitch = samples.reduce((sum, sample) => sum + sample.pitch, 0) / samples.length;
      state.sensors.neutralRoll = samples.reduce((sum, sample) => sum + sample.roll, 0) / samples.length;
      state.sensors.calibrated = true;
      ui.sensorHint.textContent = "Neutral position saved. Arm only after placing the car on a safe test stand.";
      setActivity("Neutral position calibrated", "good");
    }
    ui.calibrateButton.disabled = false;
    ui.calibrateButton.textContent = "Calibrate neutral";
  }

  function deadzone(value, size) {
    const magnitude = Math.abs(value);
    if (magnitude <= size) return 0;
    return Math.sign(value) * (magnitude - size) / (1 - size);
  }

  function computeTargets() {
    if (state.mode === "manual") {
      state.target.throttle = state.manual.throttle * state.settings.maxSpeed;
      state.target.steering = state.manual.steering * state.settings.steeringSensitivity;
      return;
    }

    if (!sensorsFresh()) {
      state.target.throttle = 0;
      state.target.steering = 0;
      if (state.armed) disarm("Sensor stream stopped");
      return;
    }

    const fused = fusedSensorValues();
    let throttle = -(fused.pitch - state.sensors.neutralPitch) / state.settings.maxTilt;
    let steering = -(fused.roll - state.sensors.neutralRoll) / state.settings.maxTilt;
    if (state.settings.invertThrottle) throttle *= -1;
    if (state.settings.invertSteering) steering *= -1;

    state.target.throttle = deadzone(clamp(throttle), state.settings.deadzone) * state.settings.maxSpeed;
    state.target.steering = deadzone(clamp(steering), state.settings.deadzone) * state.settings.steeringSensitivity;
  }

  function updateCommand() {
    computeTargets();
    const response = 1 - state.settings.smoothing;
    state.command.throttle += response * (state.target.throttle - state.command.throttle);
    state.command.steering += response * (state.target.steering - state.command.steering);
    if (Math.abs(state.command.throttle) < 0.004) state.command.throttle = 0;
    if (Math.abs(state.command.steering) < 0.004) state.command.steering = 0;
    state.command.throttle = clamp(state.command.throttle);
    state.command.steering = clamp(state.command.steering);

    renderCommand();

    if (state.armed && state.connected) {
      state.sequence += 1;
      sendJson({
        type: "control",
        sequence: state.sequence,
        throttle: state.command.throttle,
        steering: state.command.steering,
        mode: state.mode
      });
    }
  }

  function setBipolarBar(element, value) {
    const percent = clamp(value) * 50;
    element.style.width = `${Math.abs(percent)}%`;
    element.style.left = percent >= 0 ? "50%" : `${50 + percent}%`;
    element.style.background = percent >= 0 ? "var(--cyan)" : "var(--red)";
  }

  function renderCommand() {
    ui.throttleValue.textContent = `${Math.round(state.command.throttle * 100)}%`;
    ui.steeringValue.textContent = `${Math.round(state.command.steering * 100)}%`;
    setBipolarBar(ui.throttleBar, state.command.throttle);
    setBipolarBar(ui.steeringBar, state.command.steering);

    const fused = fusedSensorValues();
    const pitchOffset = clamp((fused.pitch - state.sensors.neutralPitch) / state.settings.maxTilt);
    const rollOffset = clamp((fused.roll - state.sensors.neutralRoll) / state.settings.maxTilt);
    ui.motionDot.style.transform = `translate(${rollOffset * 145}%, ${pitchOffset * 90}%)`;
    ui.pitchValue.textContent = sensorsFresh() ? `${fused.pitch.toFixed(1)}°` : "--";
    ui.rollValue.textContent = sensorsFresh() ? `${fused.roll.toFixed(1)}°` : "--";
    ui.gyroValue.textContent = state.sensors.motionValid ? `${Math.hypot(state.sensors.gyroPitchRate, state.sensors.gyroRollRate).toFixed(0)}°/s` : "--";
    ui.accelValue.textContent = state.sensors.motionValid ? `${state.sensors.acceleration.toFixed(1)} m/s²` : "--";
  }

  async function requestWakeLock() {
    try {
      if ("wakeLock" in navigator) state.wakeLock = await navigator.wakeLock.request("screen");
    } catch { /* optional capability */ }
  }

  function releaseWakeLock() {
    if (state.wakeLock) state.wakeLock.release().catch(() => {});
    state.wakeLock = null;
  }

  function arm() {
    if (!state.connected) {
      setActivity("Cannot arm without WebSocket", "bad");
      return;
    }
    if (state.claimPending) return;
    if (state.mode === "tilt" && (!state.sensors.calibrated || !sensorsFresh())) {
      setActivity("Enable sensors and calibrate before arming", "bad");
      return;
    }
    state.claimPending = true;
    ui.armText.textContent = "REQUESTING…";
    setActivity("Requesting exclusive control");
    if (!sendJson({ type: "claim" })) {
      state.claimPending = false;
      ui.armText.textContent = "ARM CONTROL";
    }
  }

  function disarm(reason = "Control disarmed", sendRelease = true) {
    const wasArmed = state.armed || state.claimPending;
    if (sendRelease && state.connected && wasArmed) sendJson({ type: "release" });
    state.armed = false;
    state.claimPending = false;
    state.target.throttle = 0;
    state.target.steering = 0;
    state.command.throttle = 0;
    state.command.steering = 0;
    ui.armButton.classList.remove("armed");
    ui.armText.textContent = "ARM CONTROL";
    ui.armIcon.textContent = "○";
    releaseWakeLock();
    renderCommand();
    if (wasArmed) setActivity(reason, reason.includes("stopped") || reason.includes("lost") ? "bad" : "neutral");
  }

  function emergencyStop() {
    sendStop(true);
    disarm("Emergency stop sent", false);
    navigator.vibrate?.([60, 40, 100]);
  }

  function setMode(mode) {
    if (state.mode === mode) return;
    disarm("Mode changed; control disarmed");
    state.mode = mode;
    const tilt = mode === "tilt";
    ui.tiltModeButton.classList.toggle("active", tilt);
    ui.manualModeButton.classList.toggle("active", !tilt);
    ui.tiltPanel.classList.toggle("hidden", !tilt);
    ui.manualPanel.classList.toggle("hidden", tilt);
  }

  function updateJoystick(event) {
    const rect = ui.joystick.getBoundingClientRect();
    const centerX = rect.left + rect.width / 2;
    const centerY = rect.top + rect.height / 2;
    const radius = rect.width * 0.38;
    let dx = event.clientX - centerX;
    let dy = event.clientY - centerY;
    const magnitude = Math.hypot(dx, dy);
    if (magnitude > radius) {
      dx *= radius / magnitude;
      dy *= radius / magnitude;
    }
    ui.joystickKnob.style.transform = `translate(${dx}px, ${dy}px)`;
    state.manual.throttle = clamp(-dy / radius);
    state.manual.steering = clamp(-dx / radius);
  }

  function releaseJoystick(pointerId = null) {
    if (pointerId !== null && state.manual.activePointer !== pointerId) return;
    state.manual.activePointer = null;
    state.manual.throttle = 0;
    state.manual.steering = 0;
    ui.joystickKnob.style.transform = "translate(0, 0)";
  }

  function directionFromPins(in1, in2) {
    if (in1 && !in2) return "FORWARD";
    if (!in1 && in2) return "REVERSE";
    return "STOPPED";
  }

  function renderTelemetry(data) {
    const bridge = data.bridge || {};
    const leftPwm = Number(bridge.leftPwm) || 0;
    const rightPwm = Number(bridge.rightPwm) || 0;
    ui.leftPwm.textContent = `${leftPwm}%`;
    ui.rightPwm.textContent = `${rightPwm}%`;
    ui.leftMotorBar.style.width = `${clamp(leftPwm, 0, 100)}%`;
    ui.rightMotorBar.style.width = `${clamp(rightPwm, 0, 100)}%`;
    ui.leftDirection.textContent = directionFromPins(bridge.leftIn1, bridge.leftIn2);
    ui.rightDirection.textContent = directionFromPins(bridge.rightIn1, bridge.rightIn2);
    ui.commandAgeValue.textContent = data.commandAgeMs >= 0 ? `${data.commandAgeMs} ms` : "idle";
    ui.clientsValue.textContent = data.clients ?? 0;
    ui.driverValue.textContent = data.driver || "--";

    const ultrasonic = data.ultrasonic || {};
    const enabled = Boolean(ultrasonic.enabled);
    const valid = Boolean(ultrasonic.valid);
    const blocked = Boolean(ultrasonic.forwardBlocked);
    const distance = Number(ultrasonic.distanceCm);

    if (!enabled) {
      ui.frontDistanceValue.textContent = "Disabled";
      ui.forwardStateValue.textContent = "No interlock";
      ui.ultrasonicStateValue.textContent = "Disabled";
      ui.sensorAgeValue.textContent = "--";
    } else {
      ui.frontDistanceValue.textContent = valid && Number.isFinite(distance)
        ? `${distance.toFixed(1)} cm`
        : "No reading";
      ui.forwardStateValue.textContent = blocked ? "REVERSE ONLY" : "CLEAR";
      ui.ultrasonicStateValue.textContent = valid
        ? "Ready"
        : ultrasonic.ready ? "No echo" : "Unavailable";
      ui.sensorAgeValue.textContent = Number(ultrasonic.ageMs) >= 0
        ? `${ultrasonic.ageMs} ms`
        : "--";
    }

    ui.forwardStateValue.classList.toggle("danger-text", blocked);
    ui.obstacleWarning.classList.toggle("hidden", !blocked);
    if (blocked) {
      const distanceText = valid && Number.isFinite(distance)
        ? `Obstacle at ${distance.toFixed(1)} cm.`
        : "Front sensor has no valid reading.";
      ui.obstacleWarningText.textContent = `${distanceText} Forward and pivot commands are disabled; reverse only.`;
    }

    if (data.hardwareError) {
      setActivity(`GPIO unavailable: ${data.hardwareError}`, "bad");
    } else if (blocked) {
      setActivity("Forward blocked by HC-SR04; reverse only", "bad");
    }
    ui.watchdogBadge.classList.toggle("active", Boolean(data.sourceActive));
    ui.watchdogBadge.textContent = data.sourceActive ? "COMMAND LIVE" : "WATCHDOG STOP";
  }

  function bindSettings() {
    const update = () => {
      state.settings.maxSpeed = Number(ui.speedSlider.value) / 100;
      state.settings.maxTilt = Number(ui.tiltSlider.value);
      state.settings.steeringSensitivity = Number(ui.steeringSlider.value) / 100;
      state.settings.deadzone = Number(ui.deadzoneSlider.value) / 100;
      state.settings.smoothing = Number(ui.smoothingSlider.value) / 100;
      state.settings.invertThrottle = ui.invertThrottle.checked;
      state.settings.invertSteering = ui.invertSteering.checked;
      ui.speedOutput.textContent = `${ui.speedSlider.value}%`;
      ui.tiltOutput.textContent = `${ui.tiltSlider.value}°`;
      ui.steeringOutput.textContent = `${state.settings.steeringSensitivity.toFixed(2)}×`;
      ui.deadzoneOutput.textContent = `${ui.deadzoneSlider.value}%`;
      ui.smoothingOutput.textContent = `${ui.smoothingSlider.value}%`;
    };
    [ui.speedSlider, ui.tiltSlider, ui.steeringSlider, ui.deadzoneSlider, ui.smoothingSlider, ui.invertThrottle, ui.invertSteering].forEach((control) => control.addEventListener("input", update));
    update();
  }

  ui.sensorButton.addEventListener("click", requestSensorAccess);
  ui.calibrateButton.addEventListener("click", calibrate);
  ui.armButton.addEventListener("click", () => (state.armed || state.claimPending) ? disarm() : arm());
  ui.stopButton.addEventListener("click", emergencyStop);
  ui.tiltModeButton.addEventListener("click", () => setMode("tilt"));
  ui.manualModeButton.addEventListener("click", () => setMode("manual"));

  ui.joystick.addEventListener("pointerdown", (event) => {
    state.manual.activePointer = event.pointerId;
    ui.joystick.setPointerCapture(event.pointerId);
    updateJoystick(event);
  });
  ui.joystick.addEventListener("pointermove", (event) => {
    if (state.manual.activePointer === event.pointerId) updateJoystick(event);
  });
  ui.joystick.addEventListener("pointerup", (event) => releaseJoystick(event.pointerId));
  ui.joystick.addEventListener("pointercancel", (event) => releaseJoystick(event.pointerId));

  document.addEventListener("visibilitychange", () => {
    if (document.hidden) disarm("Page hidden; control stopped");
    else if (state.armed) requestWakeLock();
  });
  window.addEventListener("pagehide", () => { if (state.armed) sendJson({ type: "release" }); });
  window.addEventListener("beforeunload", () => { if (state.armed) sendJson({ type: "release" }); });
  window.addEventListener("orientationchange", () => disarm("Screen rotated; recalibrate before arming"));

  bindSettings();
  installSensorListeners();
  if (!window.isSecureContext && !["localhost", "127.0.0.1"].includes(location.hostname)) {
    ui.secureWarning.classList.remove("hidden");
  }

  setInterval(updateCommand, 40); // 25 Hz control stream; server control loop remains 50 Hz.
  setInterval(() => {
    if (state.connected) sendJson({ type: "ping", clientTime: performance.now() });
    if (state.connected && performance.now() - state.lastTelemetryAt > 1800) setActivity("WebSocket connected, telemetry delayed", "bad");
  }, 1000);

  connect();
})();
