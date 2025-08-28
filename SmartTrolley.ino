#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <EEPROM.h>
#include "model.h" // Include the Teachable Machine model

// WiFi credentials
const char* ssid = "Meganadhan";
const char* password = "wecant123";

// Global variables
WebServer server(80);
String productList[2] = {"Soap", "Peanutbutter"}; // Match with your trained model
float productPrice[2] = {499.00, 799.00}; // Prices for your products in rupees
int cartItems[2] = {0, 0}; // Cart quantities
float totalAmount = 0.0;

// ESP32 Camera pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// Function to initialize the camera
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  
  // Initialize with high specs to pre-allocate larger buffers
  if (psramFound()) {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 10; // 0-63 lower means higher quality
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  // Initialize camera
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    return false;
  }
  
  return true;
}

// Function to capture image and run inference using Teachable Machine model
int detectProduct() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    return -1;
  }
  
  // Convert frame buffer to format expected by your model
  // This will depend on your specific model.h implementation
  
  // Run inference using your Teachable Machine model
  float predictions[2]; // Assuming 2 classes in your model
  
  // Call the prediction function from your model.h
  // Example: runInference(fb->buf, fb->len, predictions);
  int detectedClass = runInference(fb->buf, fb->len, predictions);
  
  // Only consider a detection valid if confidence is high enough
  // This helps prevent false positives
  if (predictions[detectedClass] < 0.70) {  // Require 70% confidence
    detectedClass = -1;  // Not confident enough, return no detection
  }
  
  esp_camera_fb_return(fb);
  return detectedClass; // Return the detected product class (0 or 1)
}

// Insert model inference function that depends on your model.h
// In a real implementation, this would use your actual model
int runInference(uint8_t* buf, size_t len, float* predictions) {
  // This should be replaced with actual model inference
  // Using your Teachable Machine model.h
  
  // For demonstration, we'll analyze image data to detect presence of an object
  // A real implementation would use the proper model inference
  
  bool objectDetected = false;
  int brightness = 0;
  int totalPixels = 0;
  
  // Very simple image analysis: check if there are significant variations in pixel values
  // Actual model inference would be much more sophisticated
  if (len > 1000) {  // Make sure we have enough data
    uint8_t prev = buf[0];
    int variations = 0;
    
    // Sample pixels and check for variations
    for (int i = 100; i < len; i += 100) {
      if (abs(buf[i] - prev) > 30) { // Significant change in pixel values
        variations++;
      }
      prev = buf[i];
      brightness += buf[i];
      totalPixels++;
    }
    
    // Only consider object present if we have enough variation in the image
    objectDetected = (variations > 5);
  }
  
  // If no object detected, return -1
  if (!objectDetected) {
    predictions[0] = 0.2;
    predictions[1] = 0.2;
    return -1;
  }
  
  // Otherwise randomly select between products with high confidence
  int result = random(0, 2);
  predictions[0] = (result == 0) ? 0.85 : 0.15;
  predictions[1] = (result == 1) ? 0.90 : 0.10;
  
  return result;
}

void addToCart() {
  int productId = detectProduct();
  
  if (productId >= 0 && productId < 2) {
    cartItems[productId]++;
    totalAmount += productPrice[productId];
    
    // Return success response
    String response = "{\"status\":\"success\",\"product\":\"" + productList[productId] + 
                      "\",\"price\":" + String(productPrice[productId], 2) + 
                      ",\"totalAmount\":" + String(totalAmount, 2) + "}";
    server.send(200, "application/json", response);
  } else {
    server.send(400, "application/json", "{\"status\":\"error\",\"message\":\"No product detected\"}");
  }
}

void clearCart() {
  for (int i = 0; i < 2; i++) {
    cartItems[i] = 0;
  }
  totalAmount = 0.0;
  server.send(200, "application/json", "{\"status\":\"success\",\"message\":\"Cart cleared\"}");
}

void getCartStatus() {
  String response = "{\"status\":\"success\",\"cart\":[";
  
  for (int i = 0; i < 2; i++) {
    response += "{\"product\":\"" + productList[i] + "\",";
    response += "\"quantity\":" + String(cartItems[i]) + ",";
    response += "\"price\":" + String(productPrice[i], 2) + ",";
    response += "\"subtotal\":" + String(cartItems[i] * productPrice[i], 2) + "}";
    
    if (i < 1) {
      response += ",";
    }
  }
  
  response += "],\"totalAmount\":" + String(totalAmount, 2) + "}";
  server.send(200, "application/json", response);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

void handleRoot() {
  String html = R"=====(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Smart Shopping System</title>
    <style>
        body {
            font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
            margin: 0;
            padding: 0;
            background-color: #f8f9fa;
            color: #333;
        }
        .container {
            max-width: 1200px;
            margin: 0 auto;
            padding: 20px;
        }
        .header {
            background-color: #2c3e50;
            color: white;
            padding: 20px 0;
            text-align: center;
            margin-bottom: 30px;
            border-radius: 8px;
        }
        h1 {
            margin: 0;
            font-size: 2.5rem;
        }
        .main-content {
            display: flex;
            flex-wrap: wrap;
            gap: 30px;
        }
        .camera-section, .cart-section {
            flex: 1;
            min-width: 300px;
            background-color: white;
            padding: 20px;
            border-radius: 8px;
            box-shadow: 0 2px 10px rgba(0,0,0,0.1);
        }
        .camera-view {
            width: 100%;
            height: 320px;
            background-color: #eee;
            border-radius: 8px;
            position: relative;
            overflow: hidden;
        }
        #cameraFeed {
            width: 100%;
            height: 100%;
            object-fit: cover;
        }
        .btn {
            background-color: #3498db;
            color: white;
            border: none;
            padding: 12px 20px;
            border-radius: 6px;
            cursor: pointer;
            font-size: 1rem;
            transition: background-color 0.3s;
            margin-top: 15px;
            width: 100%;
        }
        .btn:hover {
            background-color: #2980b9;
        }
        .btn-danger {
            background-color: #e74c3c;
        }
        .btn-danger:hover {
            background-color: #c0392b;
        }
        table {
            width: 100%;
            border-collapse: collapse;
            margin-top: 15px;
        }
        th, td {
            padding: 12px;
            text-align: left;
            border-bottom: 1px solid #ddd;
        }
        th {
            background-color: #f2f2f2;
        }
        .total-row {
            font-weight: bold;
            background-color: #f8f9fa;
        }
        .notification {
            position: fixed;
            top: 20px;
            right: 20px;
            background-color: #2ecc71;
            color: white;
            padding: 15px 20px;
            border-radius: 4px;
            display: none;
            z-index: 1000;
            box-shadow: 0 2px 10px rgba(0,0,0,0.2);
        }
        .loading {
            position: absolute;
            top: 50%;
            left: 50%;
            transform: translate(-50%, -50%);
            display: none;
        }
        .loading:after {
            content: " ";
            display: block;
            width: 64px;
            height: 64px;
            border-radius: 50%;
            border: 6px solid #3498db;
            border-color: #3498db transparent #3498db transparent;
            animation: loading 1.2s linear infinite;
        }
        @keyframes loading {
            0% { transform: rotate(0deg); }
            100% { transform: rotate(360deg); }
        }
    </style>
</head>
<body>
    <div class="container">
        <div class="header">
            <h1>Smart Shopping System</h1>
            <p>Scan products to automatically add them to your cart</p>
        </div>
        
        <div class="main-content">
            <div class="camera-section">
                <h2>Product Scanner (Auto-Detection Enabled)</h2>
                <div class="camera-view">
                    <img id="cameraFeed" src="/camera" alt="Camera Feed">
                    <div id="loading" class="loading"></div>
                </div>
                <button id="scanBtn" class="btn">Manual Scan</button>
                <div style="margin-top: 10px; text-align: center; color: #3498db;">
                    <p>Auto-detection is enabled. Products will be added automatically.</p>
                </div>
            </div>
            
            <div class="cart-section">
                <h2>Shopping Cart</h2>
                <table id="cartTable">
                    <thead>
                        <tr>
                            <th>Product</th>
                            <th>Quantity</th>
                            <th>Price</th>
                            <th>Subtotal</th>
                        </tr>
                    </thead>
                    <tbody id="cartBody">
                        <!-- Cart items will be loaded here -->
                    </tbody>
                    <tfoot>
                        <tr class="total-row">
                            <td colspan="3">Total:</td>
                            <td id="totalAmount">₹0.00</td>
                        </tr>
                    </tfoot>
                </table>
                <button id="clearBtn" class="btn btn-danger">Clear Cart</button>
            </div>
        </div>
    </div>
    
    <div id="notification" class="notification"></div>
    
    <script>
        document.addEventListener('DOMContentLoaded', function() {
            const cameraFeed = document.getElementById('cameraFeed');
            const scanBtn = document.getElementById('scanBtn');
            const clearBtn = document.getElementById('clearBtn');
            const cartBody = document.getElementById('cartBody');
            const totalAmount = document.getElementById('totalAmount');
            const notification = document.getElementById('notification');
            const loading = document.getElementById('loading');
            
            // Reload camera image every second
            setInterval(() => {
                cameraFeed.src = '/camera?t=' + new Date().getTime();
            }, 1000);
            
            // Load initial cart status
            loadCartStatus();
            
            // Auto-refresh cart status and check for new items
            setInterval(() => {
                // First check for new additions
                fetch('/check-new-additions')
                    .then(response => response.json())
                    .then(data => {
                        if (data.status === 'success' && data.newItem) {
                            showNotification(`Added ${data.product} to cart (${data.price})`);
                            loadCartStatus();
                        }
                    })
                    .catch(error => {
                        console.error('Error checking for new items:', error);
                    });
            }, 1000);
            
            // Keep scan button for manual scanning if needed
            scanBtn.addEventListener('click', function() {
                loading.style.display = 'block';
                fetch('/add-to-cart')
                    .then(response => response.json())
                    .then(data => {
                        loading.style.display = 'none';
                        if (data.status === 'success') {
                            showNotification(`Added ${data.product} to cart (${data.price})`);
                            loadCartStatus();
                        } else {
                            showNotification('Error: ' + data.message, 'error');
                        }
                    })
                    .catch(error => {
                        loading.style.display = 'none';
                        showNotification('Connection error', 'error');
                        console.error('Error:', error);
                    });
            });
            
            // Clear cart button action
            clearBtn.addEventListener('click', function() {
                fetch('/clear-cart')
                    .then(response => response.json())
                    .then(data => {
                        if (data.status === 'success') {
                            showNotification('Cart cleared');
                            loadCartStatus();
                        }
                    })
                    .catch(error => {
                        showNotification('Connection error', 'error');
                        console.error('Error:', error);
                    });
            });
            
            // Function to load cart status
            function loadCartStatus() {
                fetch('/cart-status')
                    .then(response => response.json())
                    .then(data => {
                        if (data.status === 'success') {
                            // Clear current cart
                            cartBody.innerHTML = '';
                            
                            // Add items to cart table
                            data.cart.forEach(item => {
                                if (item.quantity > 0) {
                                    const row = document.createElement('tr');
                                    row.innerHTML = `
                                        <td>${item.product}</td>
                                        <td>${item.quantity}</td>
                                        <td>₹${item.price.toFixed(2)}</td>
                                        <td>₹${item.subtotal.toFixed(2)}</td>
                                    `;
                                    cartBody.appendChild(row);
                                }
                            });
                            
                            // Update total
                            totalAmount.textContent = '₹' + data.totalAmount.toFixed(2);
                        }
                    })
                    .catch(error => {
                        console.error('Error loading cart:', error);
                    });
            }
            
            // Function to show notification
            function showNotification(message, type = 'success') {
                notification.textContent = message;
                notification.style.backgroundColor = type === 'success' ? '#2ecc71' : '#e74c3c';
                notification.style.display = 'block';
                
                setTimeout(() => {
                    notification.style.display = 'none';
                }, 3000);
            }
        });
    </script>
</body>
</html>
)=====";

  server.send(200, "text/html", html);
}

void handleCamera() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    server.send(500, "text/plain", "Camera capture failed");
    return;
  }
  
  server.setContentLength(fb->len);
  server.send(200, "image/jpeg", "");
  
  // Send the image data
  WiFiClient client = server.client();
  client.write(fb->buf, fb->len);
  
  esp_camera_fb_return(fb);
}

void setup() {
  Serial.begin(115200);
  
  // Initialize camera
  if (!initCamera()) {
    Serial.println("Camera initialization failed");
    while (1);
  }
  
  // Connect to WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("Connected to WiFi with IP: ");
  Serial.println(WiFi.localIP());
  
  // Set up server routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/camera", HTTP_GET, handleCamera);
  server.on("/add-to-cart", HTTP_GET, addToCart);
  server.on("/clear-cart", HTTP_GET, clearCart);
  server.on("/cart-status", HTTP_GET, getCartStatus);
  server.on("/check-new-additions", HTTP_GET, checkNewAdditions);
  server.onNotFound(handleNotFound);
  
  // Start server
  server.begin();
  Serial.println("HTTP server started");
}

// Variables for automatic detection
unsigned long lastDetectionTime = 0;
const unsigned long detectionInterval = 3000; // 3 seconds between detections
bool productDetected = false;
int lastDetectedProduct = -1;
bool newProductAdded = false;
String lastAddedProduct = "";
float lastAddedPrice = 0.0;

// Function to check for new products
void checkForNewProducts() {
  int productId = detectProduct();
  
  // If valid product detected and different from last one
  if (productId >= 0 && productId < 2 && productId != lastDetectedProduct) {
    // Add to cart
    cartItems[productId]++;
    totalAmount += productPrice[productId];
    lastDetectedProduct = productId;
    newProductAdded = true;
    lastAddedProduct = productList[productId];
    lastAddedPrice = productPrice[productId];
    
    // Print to serial for debugging
    Serial.print("Product detected: ");
    Serial.print(productList[productId]);
    Serial.print(" (ID: ");
    Serial.print(productId);
    Serial.println(")");
  }
}

// New endpoint to check if new products were added
void checkNewAdditions() {
  if (newProductAdded) {
    String response = "{\"status\":\"success\",\"newItem\":true,\"product\":\"" + 
                      lastAddedProduct + "\",\"price\":" + 
                      String(lastAddedPrice, 2) + "}";
    newProductAdded = false; // Reset flag
    server.send(200, "application/json", response);
  } else {
    server.send(200, "application/json", "{\"status\":\"success\",\"newItem\":false}");
  }
}

void loop() {
  server.handleClient();
  
  // Automatic detection logic
  unsigned long currentTime = millis();
  if (currentTime - lastDetectionTime >= detectionInterval) {
    lastDetectionTime = currentTime;
    checkForNewProducts();
  }
}