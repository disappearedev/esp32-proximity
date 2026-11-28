// lib/main.dart
// Dart / Flutter 3.x / Android APK / Target: Mobile App

import 'dart:async';
import 'dart:convert';
import 'dart:math' as math;
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:http/http.dart' as http;

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setPreferredOrientations([
    DeviceOrientation.portraitUp,
    DeviceOrientation.portraitDown,
  ]);
  runApp(const ProximityApp());
}

class ProximityApp extends StatelessWidget {
  const ProximityApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Sensor Proximidad ESP32',
      debugShowCheckedModeBanner: false,
      themeMode: ThemeMode.dark,
      darkTheme: ThemeData(
        useMaterial3: true,
        brightness: Brightness.dark,
        colorScheme: ColorScheme.dark(
          primary: const Color(0xFF58A6FF),
          secondary: const Color(0xFF2EA043),
          surface: const Color(0xFF161B22),
          background: const Color(0xFF0D1117),
          error: const Color(0xFFF85149),
        ),
        scaffoldBackgroundColor: const Color(0xFF0D1117),
      ),
      home: const DashboardScreen(),
    );
  }
}

class DashboardScreen extends StatefulWidget {
  const DashboardScreen({super.key});

  @override
  State<DashboardScreen> createState() => _DashboardScreenState();
}

class _DashboardScreenState extends State<DashboardScreen> with SingleTickerProviderStateMixin {
  // Configuración de red
  String _esp32Ip = "192.168.4.1";
  bool _isConnected = false;
  bool _isPolling = true;
  int _latencyMs = 0;
  String _connectionStatusText = "Buscando sensor...";

  // Datos del sensor
  double _distanceCm = -1.0;
  bool _isValidReading = false;
  bool _useInches = false;

  // Alerta de proximidad y vibración
  double _alertThresholdCm = 20.0;
  bool _vibrationEnabled = true;
  DateTime _lastVibrateTime = DateTime.fromMillisecondsSinceEpoch(0);

  // Historial para gráfica en vivo (máximo 40 muestras)
  final List<double> _history = [];
  static const int _maxHistoryLength = 40;

  Timer? _pollTimer;
  late AnimationController _radarController;

  @override
  void initState() {
    super.initState();
    _radarController = AnimationController(
      vsync: this,
      duration: const Duration(milliseconds: 1400),
    )..repeat();

    _startPolling();
  }

  @override
  void dispose() {
    _pollTimer?.cancel();
    _radarController.dispose();
    super.dispose();
  }

  void _startPolling() {
    _pollTimer?.cancel();
    _pollTimer = Timer.periodic(const Duration(milliseconds: 150), (_) {
      if (_isPolling) {
        _fetchDistance();
      }
    });
  }

  Future<void> _fetchDistance() async {
    final uri = Uri.parse('http://$_esp32Ip/distance');
    final stopwatch = Stopwatch()..start();

    try {
      final response = await http.get(uri).timeout(const Duration(milliseconds: 600));
      stopwatch.stop();

      if (response.statusCode == 200 && mounted) {
        final Map<String, dynamic> data = jsonDecode(response.body);
        final double rawDistance = (data['distance'] as num).toDouble();
        final bool valid = data['valid'] == true && rawDistance >= 2.0 && rawDistance <= 400.0;

        setState(() {
          _isConnected = true;
          _latencyMs = stopwatch.elapsedMilliseconds;
          _isValidReading = valid;
          _distanceCm = rawDistance;
          _connectionStatusText = "Conectado al ESP32";

          if (valid) {
            _history.add(_distanceCm);
            if (_history.length > _maxHistoryLength) {
              _history.removeAt(0);
            }

            // Disparar retroalimentación háptica si cruza el umbral de alerta
            if (_vibrationEnabled && _distanceCm <= _alertThresholdCm) {
              final now = DateTime.now();
              if (now.difference(_lastVibrateTime).inMilliseconds > 400) {
                _lastVibrateTime = now;
                HapticFeedback.heavyImpact();
              }
            }
          }
        });
      }
    } catch (_) {
      if (mounted) {
        setState(() {
          _isConnected = false;
          _isValidReading = false;
          _connectionStatusText = "Sin conexión ($stopwatch.elapsedMilliseconds ms)";
        });
      }
    }
  }

  Color _getStatusColor() {
    if (!_isConnected || !_isValidReading) return const Color(0xFF8B949E);
    if (_distanceCm <= 12.0) return const Color(0xFFF85149); // Peligro
    if (_distanceCm <= 28.0) return const Color(0xFFD29922); // Precaución
    return const Color(0xFF2EA043); // Seguro
  }

  String _getStatusLabel() {
    if (!_isConnected) return "DESCONECTADO";
    if (!_isValidReading) return "FUERA DE RANGO";
    if (_distanceCm <= 12.0) return "PELIGRO - MUY CERCA";
    if (_distanceCm <= 28.0) return "PRECAUCIÓN";
    return "SEGURO";
  }

  void _showSettingsDialog() {
    final controller = TextEditingController(text: _esp32Ip);
    showDialog(
      context: context,
      builder: (ctx) => AlertDialog(
        backgroundColor: const Color(0xFF161B22),
        title: const Text('Configuración ESP32'),
        content: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            const Text(
              'IP del Servidor ESP32 (por defecto en modo AP es 192.168.4.1):',
              style: TextStyle(fontSize: 13, color: Color(0xFF8B949E)),
            ),
            const SizedBox(height: 12),
            TextField(
              controller: controller,
              keyboardType: TextInputType.text,
              style: const TextStyle(color: Colors.white, fontFamily: 'monospace'),
              decoration: const InputDecoration(
                border: OutlineInputBorder(),
                prefixIcon: Icon(Icons.wifi, color: Color(0xFF58A6FF)),
                hintText: '192.168.4.1',
              ),
            ),
          ],
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(ctx),
            child: const Text('Cancelar'),
          ),
          FilledButton(
            onPressed: () {
              final newIp = controller.text.trim();
              if (newIp.isNotEmpty) {
                setState(() {
                  _esp32Ip = newIp;
                  _isConnected = false;
                  _history.clear();
                });
              }
              Navigator.pop(ctx);
            },
            child: const Text('Guardar'),
          ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final statusColor = _getStatusColor();
    final double displayValue = _useInches && _distanceCm >= 0
        ? (_distanceCm / 2.54)
        : _distanceCm;
    final String unitString = _useInches ? "in" : "cm";

    return Scaffold(
      appBar: AppBar(
        title: const Text(
          'ESP32 Proximity',
          style: TextStyle(fontWeight: FontWeight.bold, fontSize: 18),
        ),
        backgroundColor: const Color(0xFF161B22),
        elevation: 0,
        actions: [
          IconButton(
            icon: Icon(
              _isPolling ? Icons.pause_circle_outline : Icons.play_circle_outline,
              color: _isPolling ? const Color(0xFF58A6FF) : Colors.grey,
            ),
            tooltip: _isPolling ? 'Pausar Lectura' : 'Reanudar Lectura',
            onPressed: () => setState(() => _isPolling = !_isPolling),
          ),
          IconButton(
            icon: const Icon(Icons.settings_outlined),
            tooltip: 'Ajustar IP',
            onPressed: _showSettingsDialog,
          ),
        ],
      ),
      body: SingleChildScrollView(
        padding: const EdgeInsets.symmetric(horizontal: 16.0, vertical: 12.0),
        child: Column(
          children: [
            // Barra de estado de conexión
            _buildConnectionCard(),
            const SizedBox(height: 16),

            // Widget principal de medición con efecto radar
            _buildMeasurementCard(statusColor, displayValue, unitString),
            const SizedBox(height: 16),

            // Tarjeta de ajuste de umbral de proximidad
            _buildThresholdCard(),
            const SizedBox(height: 16),

            // Gráfica de telemetría en tiempo real
            _buildHistoryGraphCard(statusColor),
          ],
        ),
      ),
    );
  }

  Widget _buildConnectionCard() {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 10),
      decoration: BoxDecoration(
        color: const Color(0xFF161B22),
        borderRadius: BorderRadius.circular(12),
        border: Border.all(
          color: _isConnected ? const Color(0xFF2EA043).withOpacity(0.4) : const Color(0xFF30363D),
        ),
      ),
      child: Row(
        children: [
          Container(
            width: 10,
            height: 10,
            decoration: BoxDecoration(
              shape: BoxShape.circle,
              color: _isConnected ? const Color(0xFF2EA043) : const Color(0xFFF85149),
            ),
          ),
          const SizedBox(width: 10),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  _connectionStatusText,
                  style: const TextStyle(fontWeight: FontWeight.w600, fontSize: 13),
                ),
                Text(
                  'Host: $_esp32Ip ${_isConnected ? "• ${_latencyMs}ms" : ""}',
                  style: const TextStyle(color: Color(0xFF8B949E), fontSize: 11),
                ),
              ],
            ),
          ),
          GestureDetector(
            onTap: () => setState(() => _useInches = !_useInches),
            child: Container(
              padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 4),
              decoration: BoxDecoration(
                color: const Color(0xFF21262D),
                borderRadius: BorderRadius.circular(8),
                border: Border.all(color: const Color(0xFF30363D)),
              ),
              child: Text(
                _useInches ? "Unidad: IN" : "Unidad: CM",
                style: const TextStyle(fontSize: 11, fontWeight: FontWeight.bold, color: Color(0xFF58A6FF)),
              ),
            ),
          ),
        ],
      ),
    );
  }

  Widget _buildMeasurementCard(Color statusColor, double displayValue, String unit) {
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(24),
      decoration: BoxDecoration(
        color: const Color(0xFF161B22),
        borderRadius: BorderRadius.circular(16),
        border: Border.all(color: statusColor.withOpacity(0.35), width: 1.5),
        boxShadow: [
          BoxShadow(
            color: statusColor.withOpacity(0.08),
            blurRadius: 20,
            spreadRadius: 2,
          ),
        ],
      ),
      child: Column(
        children: [
          // Etiqueta de estado
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 6),
            decoration: BoxDecoration(
              color: statusColor.withOpacity(0.2),
              borderRadius: BorderRadius.circular(20),
              border: Border.all(color: statusColor, width: 1.2),
            ),
            child: Text(
              _getStatusLabel(),
              style: TextStyle(
                color: statusColor,
                fontWeight: FontWeight.bold,
                fontSize: 12,
                letterSpacing: 0.8,
              ),
            ),
          ),
          const SizedBox(height: 20),

          // Radar animado y lectura central
          Stack(
            alignment: Alignment.center,
            children: [
              AnimatedBuilder(
                animation: _radarController,
                builder: (context, child) {
                  return CustomPaint(
                    size: const Size(220, 220),
                    painter: RadarPainter(
                      progress: _radarController.value,
                      color: statusColor,
                      distanceCm: _distanceCm,
                      isValid: _isValidReading && _isConnected,
                    ),
                  );
                },
              ),
              Column(
                mainAxisSize: MainAxisSize.min,
                children: [
                  Text(
                    _isValidReading && _isConnected
                        ? displayValue.toStringAsFixed(1)
                        : "---",
                    style: TextStyle(
                      fontSize: 48,
                      fontWeight: FontWeight.w900,
                      color: statusColor,
                      fontFamily: 'monospace',
                    ),
                  ),
                  Text(
                    unit,
                    style: const TextStyle(
                      fontSize: 16,
                      color: Color(0xFF8B949E),
                      fontWeight: FontWeight.w500,
                    ),
                  ),
                ],
              ),
            ],
          ),

          const SizedBox(height: 20),

          // Barra lineal indicadora
          ClipRRect(
            borderRadius: BorderRadius.circular(8),
            child: LinearProgressIndicator(
              value: (_isValidReading && _isConnected)
                  ? (1.0 - (_distanceCm.clamp(0.0, 100.0) / 100.0))
                  : 0.0,
              minHeight: 10,
              backgroundColor: const Color(0xFF21262D),
              valueColor: AlwaysStoppedAnimation<Color>(statusColor),
            ),
          ),
          const SizedBox(height: 6),
          const Row(
            mainAxisAlignment: MainAxisAlignment.spaceBetween,
            children: [
              Text("Lejos (>100cm)", style: TextStyle(color: Color(0xFF8B949E), fontSize: 10)),
              Text("Cerca (0cm)", style: TextStyle(color: Color(0xFF8B949E), fontSize: 10)),
            ],
          ),
        ],
      ),
    );
  }

  Widget _buildThresholdCard() {
    return Container(
      padding: const EdgeInsets.all(16),
      decoration: BoxDecoration(
        color: const Color(0xFF161B22),
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: const Color(0xFF30363D)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            mainAxisAlignment: MainAxisAlignment.spaceBetween,
            children: [
              Row(
                children: [
                  Icon(Icons.vibration, color: _vibrationEnabled ? const Color(0xFF58A6FF) : Colors.grey, size: 20),
                  const SizedBox(width: 8),
                  const Text('Alarma por Vibración', style: TextStyle(fontWeight: FontWeight.w600, fontSize: 14)),
                ],
              ),
              Switch(
                value: _vibrationEnabled,
                onChanged: (val) => setState(() => _vibrationEnabled = val),
              ),
            ],
          ),
          const SizedBox(height: 8),
          Row(
            mainAxisAlignment: MainAxisAlignment.spaceBetween,
            children: [
              const Text('Umbral de distancia:', style: TextStyle(color: Color(0xFF8B949E), fontSize: 12)),
              Text(
                '${_alertThresholdCm.toInt()} cm',
                style: const TextStyle(fontWeight: FontWeight.bold, color: Color(0xFF58A6FF)),
              ),
            ],
          ),
          Slider(
            value: _alertThresholdCm,
            min: 5.0,
            max: 60.0,
            divisions: 55,
            label: '${_alertThresholdCm.toInt()} cm',
            onChanged: (val) => setState(() => _alertThresholdCm = val),
          ),
        ],
      ),
    );
  }

  Widget _buildHistoryGraphCard(Color statusColor) {
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(16),
      decoration: BoxDecoration(
        color: const Color(0xFF161B22),
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: const Color(0xFF30363D)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          const Row(
            mainAxisAlignment: MainAxisAlignment.spaceBetween,
            children: [
              Text('Historial en Tiempo Real', style: TextStyle(fontWeight: FontWeight.w600, fontSize: 14)),
              Text('Últimas 40 muestras', style: TextStyle(color: Color(0xFF8B949E), fontSize: 11)),
            ],
          ),
          const SizedBox(height: 14),
          SizedBox(
            height: 90,
            width: double.infinity,
            child: _history.isEmpty
                ? const Center(
                    child: Text(
                      'Esperando muestras del sensor...',
                      style: TextStyle(color: Color(0xFF8B949E), fontSize: 12),
                    ),
                  )
                : CustomPaint(
                    painter: SparklineChartPainter(
                      data: _history,
                      lineColor: statusColor,
                    ),
                  ),
          ),
        ],
      ),
    );
  }
}

// Pintor de radar y anillos concéntricos
class RadarPainter extends CustomPainter {
  final double progress;
  final Color color;
  final double distanceCm;
  final bool isValid;

  RadarPainter({
    required this.progress,
    required this.color,
    required this.distanceCm,
    required this.isValid,
  });

  @override
  void paint(Canvas canvas, Size size) {
    final center = Offset(size.width / 2, size.height / 2);
    final maxRadius = size.width / 2;

    final ringPaint = Paint()
      ..color = const Color(0xFF21262D)
      ..style = PaintingStyle.stroke
      ..strokeWidth = 1.0;

    // Anillos estáticos
    for (int i = 1; i <= 3; i++) {
      canvas.drawCircle(center, maxRadius * (i / 3.0), ringPaint);
    }

    // Onda expansiva animada
    if (isValid) {
      final waveRadius = maxRadius * progress;
      final wavePaint = Paint()
        ..color = color.withOpacity((1.0 - progress) * 0.45)
        ..style = PaintingStyle.stroke
        ..strokeWidth = 2.5;

      canvas.drawCircle(center, waveRadius, wavePaint);
    }
  }

  @override
  bool shouldRepaint(covariant RadarPainter oldDelegate) => true;
}

// Pintor de gráfica de serie temporal (Sparkline)
class SparklineChartPainter extends CustomPainter {
  final List<double> data;
  final Color lineColor;

  SparklineChartPainter({required this.data, required this.lineColor});

  @override
  void paint(Canvas canvas, Size size) {
    if (data.length < 2) return;

    double maxVal = data.reduce(math.max);
    double minVal = data.reduce(math.min);
    if (maxVal - minVal < 10) {
      maxVal += 5;
      minVal = math.max(0, minVal - 5);
    }

    final path = Path();
    final fillPath = Path();

    final dx = size.width / (data.length - 1);

    for (int i = 0; i < data.length; i++) {
      final normalized = (data[i] - minVal) / (maxVal - minVal);
      final y = size.height - (normalized * size.height);
      final x = i * dx;

      if (i == 0) {
        path.moveTo(x, y);
        fillPath.moveTo(x, size.height);
        fillPath.lineTo(x, y);
      } else {
        path.lineTo(x, y);
        fillPath.lineTo(x, y);
      }
    }

    fillPath.lineTo(size.width, size.height);
    fillPath.close();

    // Relleno degradado
    final fillPaint = Paint()
      ..shader = LinearGradient(
        begin: Alignment.topCenter,
        end: Alignment.bottomCenter,
        colors: [
          lineColor.withOpacity(0.25),
          lineColor.withOpacity(0.0),
        ],
      ).createShader(Rect.fromLTWH(0, 0, size.width, size.height))
      ..style = PaintingStyle.fill;

    canvas.drawPath(fillPath, fillPaint);

    // Línea de trazo
    final strokePaint = Paint()
      ..color = lineColor
      ..strokeWidth = 2.0
      ..style = PaintingStyle.stroke
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round;

    canvas.drawPath(path, strokePaint);
  }

  @override
  bool shouldRepaint(covariant SparklineChartPainter oldDelegate) => true;
}
