(() => {
    const statusFeed = document.getElementById('status-feed');
    const lastCommand = document.getElementById('last-cmd');
    const connection = document.getElementById('conn-badge');
    const movementLog = document.getElementById('movement-log');
    const speedSlider = document.getElementById('speed-slider');
    const speedValue = document.getElementById('speed-value');

    // Change this address to the IP address assigned to the Arduino.
    // const arduinoIp = window.FORMULA_ARDUINO_IP || 'wss://ws-formula.mercantec.tech';
    // const wsUrl = `ws://${arduinoIp}:81`;
	const wsUrl = `wss://ws-formula.mercantec.tech`;
    const storageKey = 'formula-movement-log';

    // The labels are used by the website; the values are sent to the Arduino.
    const commands = {
        FORWARD: 'F',
        LEFT: 'L',
        STOP: 'S',
        RIGHT: 'R',
        REVERSE: 'B',
        TURN_LEFT: 'TL',
        TURN_RIGHT: 'TR',
        CALIBRATE: 'C',
    };

	const labels = {
		FORWARD: 'Arduino moved forward',
		REVERSE: 'Arduino moved in reverse',
		LEFT: 'Arduino turned left',
		RIGHT: 'Arduino turned right',
		STOP: 'Arduino stopped',
		TURN_LEFT: 'Arduino turned on the spot to the left',
		TURN_RIGHT: 'Arduino turned on the spot to the right',
		CALIBRATE: 'Arduino started calibrating',
	};

    // formula.js is loaded globally, so do nothing on pages without the controller.
    if (!statusFeed || !lastCommand || !connection || !movementLog) return;

    let socket = null;
    let reconnectTimer = null;
    let isConnecting = false;

    const setConnectionState = (state, text) => {
        connection.dataset.state = state;
        connection.textContent = text;
    };

    const readMovements = () => {
        try {
            return JSON.parse(localStorage.getItem(storageKey) || '[]');
        } catch {
            return [];
        }
    };

    const drawMovements = (movements) => {
        movementLog.replaceChildren();

        if (!movements.length) {
            const empty = document.createElement('p');
            empty.className = 'formula-movement-empty';
            empty.textContent = 'No movements recorded yet.';
            movementLog.append(empty);
            return;
        }

        movements.forEach((movement) => {
            const entry = document.createElement('div');
            entry.className = 'formula-movement';

            const description = document.createElement('strong');
            description.textContent = movement.label;

            const timestamp = document.createElement('time');
            timestamp.dateTime = movement.iso;
            timestamp.textContent = movement.time;

            entry.append(description, timestamp);
            movementLog.append(entry);
        });
    };

    const addMovement = (command) => {
        const now = new Date();
        const movements = [{
            label: labels[command] || `Arduino received ${command}`,
            iso: now.toISOString(),
            time: now.toLocaleString('en-GB'),
        }, ...readMovements()].slice(0, 20);

        localStorage.setItem(storageKey, JSON.stringify(movements));
        drawMovements(movements);
    };

    const scheduleReconnect = () => {
        if (reconnectTimer !== null) return;
        reconnectTimer = window.setTimeout(() => {
            reconnectTimer = null;
            connect();
        }, 2000);
    };

    const connect = () => {
        if (isConnecting || socket?.readyState === WebSocket.OPEN) return;

        isConnecting = true;
        setConnectionState('connecting', 'Connecting to the car...');

        try {
            socket = new WebSocket(wsUrl);
        } catch (error) {
            console.error('Could not create WebSocket:', error);
            isConnecting = false;
            setConnectionState('disconnected', 'Disconnected from the car');
            scheduleReconnect();
            return;
        }

        socket.addEventListener('open', () => {
            isConnecting = false;

            activeCommand = null;
            socket.send('S');

            setConnectionState('connecting', 'Checking Arduino connection...');
            statusFeed.textContent = `> [${new Date().toLocaleTimeString('en-GB')}] WebSocket connected`;

            setSpeed();
        });

		socket.addEventListener('message', (event) => {
			if (event.data === '__arduino:online') {
				setConnectionState('connected', 'Arduino connected');
			}
		
			if (event.data === '__arduino:offline') {
				setConnectionState('disconnected', 'Arduino disconnected');
			}
		});

        socket.addEventListener('close', () => {
            stopMovement();
            isConnecting = false;
            setConnectionState('disconnected', 'Disconnected from the car');
            statusFeed.textContent = `> [${new Date().toLocaleTimeString('en-GB')}] WebSocket disconnected`;
            scheduleReconnect();
        });

        socket.addEventListener('error', (error) => {
            console.error('WebSocket error:', error);
            socket.close();
        });
    };

    const sendCommand = (command) => {
        const payload = commands[command];

        if (!payload) return;
        if (!socket || socket.readyState !== WebSocket.OPEN) {
            statusFeed.textContent = '> WebSocket is not connected';
            return;
        }

        socket.send(payload);
        lastCommand.textContent = command;
        statusFeed.textContent = `> [${new Date().toLocaleTimeString('en-GB')}] Command sent: ${command} (${payload})`;
        addMovement(command);
    };

    const setSpeed = () => {
        if (!speedSlider || !speedValue) return;

        const percentage = Number(speedSlider.value);
        const pwm = Math.round(percentage * 255 / 100);

        speedValue.textContent = `${percentage}%`;

        if (socket?.readyState === WebSocket.OPEN) {
            socket.send(`V:${pwm}`);
        }
    };

    let activeCommand = null;

    const startMovement = (command) => {
        if (!commands[command]) return;

        if (command === 'STOP') {
            stopMovement();
            return;
        }

        if (socket?.readyState !== WebSocket.OPEN) return;

        activeCommand = command;
    };

    const stopMovement = () => {

        activeCommand = null;

        document.querySelectorAll('[data-command]').forEach(button => {
            button.classList.remove('pressed');
        });

        if (socket?.readyState === WebSocket.OPEN) {
            sendCommand('STOP');
        }
    };

    setInterval(() => {
        if (!activeCommand) return;

        if (socket?.readyState !== WebSocket.OPEN) {
            stopMovement();
            return;
        }

        // Do not add more movement commands if data is still queued
        if (socket.bufferedAmount > 0) return;

        socket.send(commands[activeCommand]);
    }, 100);

    document.querySelectorAll('[data-command]').forEach((button) => {
        button.style.touchAction = 'none';

        button.addEventListener('pointerdown', (event) => {
            if (!event.isPrimary || event.button !== 0) return;

            event.preventDefault();
            button.setPointerCapture(event.pointerId);

            startMovement(button.dataset.command);
            button.classList.add('pressed');
        });

        ['pointerup', 'pointercancel', 'lostpointercapture'].forEach(eventName => {
            button.addEventListener(eventName, () => {
                if (activeCommand === button.dataset.command) {
                    stopMovement();
                }

                button.classList.remove('pressed');
            });
        });
    });

    const keys = {
        ArrowUp: 'FORWARD',
        ArrowDown: 'REVERSE',
        ArrowLeft: 'LEFT',
        ArrowRight: 'RIGHT',
        ' ': 'STOP',
    };

    document.addEventListener('keydown', (event) => {
        if (event.target === speedSlider) return;
        const command = keys[event.key];
        if (!command) return;

        event.preventDefault();
        if (event.repeat) return;

        startMovement(command);
    });

    document.addEventListener('keyup', (event) => {
        if (event.target === speedSlider) return;
        const command = keys[event.key];
        if (!command) return;

        event.preventDefault();

        if (activeCommand === command) {
            stopMovement();
        }
    });

    window.addEventListener('blur', stopMovement);

    document.addEventListener('visibilitychange', () => {
        if (document.hidden) {
            stopMovement();
        }
    });

    window.addEventListener('beforeunload', () => socket?.close());
    speedSlider?.addEventListener('input', setSpeed);
    drawMovements(readMovements());
    connect();
})();
