# ESP32-NAT Router +

## Advanced topics

### Interpreting the on board LED :

The on-board LED of the ESP32 serves as an indicator of its status. If the device is connected to the upstream access point, the LED will be turned on. 

For example, 

if one device is connected to the ESP32 and the device is connected to the upstream access point, the LED will blink as follows: `*****.*****. `

Conversely, if two devices are connected to the ESP32, but the device is not connected to the upstream access point, the LED will blink as follows: `....*.*....`

### Button Menu :

The Button Menu feature of the ESP32-NAT Router + currently provides three settings that can be accessed by following these steps:

- Toggle Led   (which allows you to turn the LED on or off temporarily)

- Toggle web server  (which allows you to turn on or off the webserver temporarily

- Erase Flash   (which will erase all data from flash memory).
#### Usage :
1. Hold down the **BOOT** button for 3 seconds to enter the menu mode. The LED will indicate that the device has entered the menu mode.

2. Click the button once to cycle through the menu options. 

3. Holding the button for 3 seconds will select the current menu option. The LED will indicate current menu step and also succes indication after long press for 3sec. 

To go back to the normal mode, perform more than 3 steps. Note that if you release the button without selecting any option, the menu will reset automatically after 15 sec. 

### OTA Update :

OTA (Over-The-Air) update is a method of updating the firmware of a device through a wireless network connection. This method eliminates the need for physical access to the device and can be done remotely, making it a convenient way to update the firmware.
 To perform an OTA update on the ESP32-NAT Router +, follow these steps:

1. Go to the "Info" page in the web interface of the router
2. Click on the "Update" button
3. Select the desired firmware for the update

Once the update process begins, the device will automatically download and install the new firmware. This process may take a few minutes to complete, depending on the size of the firmware update.

Please note that during an OTA update, the device may become temporarily unavailable or unresponsive. This is normal and should not be a cause for concern.
Also, it's important to ensure that the firmware being updated is compatible with the device and that there is a stable network connection. Failure to do so can result in errors and damage to the device.
By following these steps, you can update the firmware of your ESP32-NAT Router + remotely and keep it running smoothly with the latest features and improvements. 

### MAC Filter :

The MAC Filter feature provides a way to control device access to your network by filtering devices based on their MAC addresses. This documentation will guide you through enabling the MAC filter, managing the MAC filter list, and configuring actions for allowed and denied devices.

#### Managing MAC Filter List
List will be found in **Info** page
1. To add a device, click the ADD button when the device is connected.
2. In the list, configure actions using the ALLOW and DENY options.
3. Use the REMOVE button in the list to remove a device.

#### Example Workflow

1. **Enable MAC Filter:** Navigate to settings and enable MAC Filter.
2. **Add Device:** When a new device connects, click ADD in the MAC filter list.
3. **Configure Action:** Choose ALLOW or DENY the list type.
4. **Remove Device**
   

### Settings :

They are several settings are provided to manage router insections :

1. Custmization

2. Admin settings

3. AP settings

4. STA settings

5. Static IP Settings

6. Advanced settings

### Settings & Web UI Features

#### Customization
- **Enable dark mode:** Switch UI between light and dark theme.
- **Enable LED indicator:** Enable or disable the onboard status LED.
- **Enable web server:** Enable or disable the HTTP config server.
- **Enable MAC filter:** Enforce the Allow/Deny MAC filter list on the SoftAP.

#### AP Settings
- **SSID / Password:** Configure SoftAP name and WPA2-PSK password (leave password `< 8` chars for open AP).
- **Hide AP SSID:** Stop broadcasting the SoftAP SSID in beacons (`ap_hidden`).

#### STA Settings
- **SSID / Password:** Configure upstream router credentials (also supports connecting to hidden upstream SSIDs by entering them manually).
- **Enterprise Username / Identity:** Optional WPA2-Enterprise credentials (leave blank for standard WPA/WPA2/WPA3).

#### Static IP Settings
- **Static IP / Subnet Mask / Gateway:** Optional static STA IPv4 configuration (leave empty to use DHCP).

#### Admin Settings
- **Username / Password:** Credentials for `/login` cookie-session authentication (leave both blank to disable the login prompt).
- **Login failed attempts / Lock-out period (minutes):** Brute-force protection settings for `/login`.

#### Advance Settings
- **AP IP:** Custom IPv4 address for the SoftAP interface (default `192.168.4.1`).
- **Enable custom DNS / DNS IP:** Override the DNS IP handed out to SoftAP clients via DHCP (falls back to `1.1.1.1` when empty).
- **Random MAC address / MAC address:** Randomize AP MAC or specify a custom AP MAC.
- **Hostname:** Device hostname sent to the upstream router's DHCP server and SoftAP (`esp_netif_set_hostname`).
- **Watchdog (s, 0=off):** Automatically reboots if the STA stays disconnected for the configured duration (`0` disables STA disconnect reboot; SoftAP/low-heap liveness checks still self-heal).
- **Auto reboot (h, 0=off):** Scheduled reboot after N hours of uptime (`0` disables, max `720`).
- **Wi-Fi TX Power / AP Bandwidth:** Adjust max RF TX power (`5`–`20 dBm`) and SoftAP channel width (`20 MHz` reliable vs `40 MHz` max throughput).

#### Info Page Features
- **Connected Users:** View active SoftAP clients (IP + MAC), add them to the MAC Filter, or **Kick** (deauth) a client immediately.
- **Port Forwarding:** Add/remove TCP or UDP NAPT port forwarding rules persistently in NVS (`Ext Port -> Internal IP:Int Port`).
- **OTA Update:** Upload a new single application `.bin` (`esp32nat_Router+_vX.X.X.bin`).

#### Setup Captive Portal
When no upstream `ssid` is configured yet, connecting to the SoftAP starts a lightweight setup DNS responder redirecting captive-portal checks straight to `/login` for first-time setup. Once an uplink SSID is saved, the captive portal stays off during normal routing.

### Command Line Interface

To configure the WiFi settings of the ESP32 NAT Router +, you can use a serial console such as Putty or GtkTerm with a baud rate of 115200 bps. Use the "set_sta" and "set_ap" command to configure the WiFi settings. These changes are stored persistently in NVS and will be applied after the device is restarted. You can use the "show" command to view the current configuration. The NVS namespace used for the configuration parameters is "esp32_nat".

```
help 
  Print the list of registered commands

free 
  Get the current size of free heap memory

heap 
  Get minimum size of free heap memory that was available during program execu
  tion

version 
  Get version of chip and SDK

restart 
  Software reset of the chip

deep_sleep  [-t <t>] [--io=<n>] [--io_level=<0|1>]
  Enter deep sleep mode. Two wakeup modes are supported: timer and GPIO. If no
  wakeup option is specified, will sleep indefinitely.
  -t, --time=<t>  Wake up time, ms
      --io=<n>  If specified, wakeup using GPIO with given number
  --io_level=<0|1>  GPIO level to trigger wakeup

light_sleep  [-t <t>] [--io=<n>]... [--io_level=<0|1>]...
  Enter light sleep mode. Two wakeup modes are supported: timer and GPIO. Mult
  iple GPIO pins can be specified using pairs of 'io' and 'io_level' arguments
  . Will also wake up on UART input.
  -t, --time=<t>  Wake up time, ms
      --io=<n>  If specified, wakeup using GPIO with given number
  --io_level=<0|1>  GPIO level to trigger wakeup

tasks 
  Get information about running tasks

nvs_set  <key> <type> -v <value>
  Set key-value pair in selected namespace.
Examples:
 nvs_set VarName i32 -v 
  123 
 nvs_set VarName str -v YourString 
 nvs_set VarName blob -v 0123456789abcdef 
         <key>  key of the value to be set
        <type>  type can be: i8, u8, i16, u16 i32, u32 i64, u64, str, blob
  -v, --value=<value>  value to be stored

nvs_get  <key> <type>
  Get key-value pair from selected namespace. 
Example: nvs_get VarName i32
         <key>  key of the value to be read
        <type>  type can be: i8, u8, i16, u16 i32, u32 i64, u64, str, blob

nvs_erase  <key>
  Erase key-value pair from current namespace
         <key>  key of the value to be erased

nvs_namespace  <namespace>
  Set current namespace
   <namespace>  namespace of the partition to be selected

nvs_list  <partition> [-n <namespace>] [-t <type>]
  List stored key-value pairs stored in NVS.Namespace and type can be specified
  to print only those key-value pairs.

Following command list variables stored inside 'nvs' partition, under namespace 'storage' with type uint32_t
  Example: nvs_list nvs -n storage -t u32 

   <partition>  partition name
  -n, --namespace=<namespace>  namespace name
  -t, --type=<type>  type can be: i8, u8, i16, u16 i32, u32 i64, u64, str, blob

nvs_erase_namespace  <namespace>
  Erases specified namespace
   <namespace>  namespace to be erased

set_sta <ssid> <passwd> [-u <ent_username>] [-a <ent_identity>]
  Set SSID and password of the STA interface

set_sta_static <ip> <subnet> <gw>
  Set Static IP for the STA interface

set_ap <ssid> <passwd>
  Set SSID and password of the SoftAP

set_ap_hidden <0|1>
  Hide or unhide SoftAP SSID broadcast

set_ap_ip <ip>
  Set IP for the AP interface

set_ap_dns <ip>
  Set custom AP DNS IP ("" to disable)

set_sta_mac <mac> / set_ap_mac <mac>
  Set custom STA or AP MAC xx:xx:xx:xx:xx:xx ("" to clear)

set_hostname <name>
  Set device hostname ("" to clear)

set_watchdog <seconds>
  Set STA reconnect watchdog timeout in seconds (0=off)

kick <mac>
  Disconnect a connected AP client by MAC

portmap [add|del] [TCP|UDP] <ext_portno> <int_ip> <int_portno>
  Add or delete a portmapping on the router

show / status
  Print current router configuration, IP, connected stations, and portmaps

reset
  Erase saved router settings and restart
```
