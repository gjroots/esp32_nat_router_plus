var table = document.getElementsByTagName('table')[0],
	networkInfo = getE('networksFound'),
	scanInfo = getE('spinner-container'),
	apMAC = getE('apMAC'),
	selectAll = getE('selectAll'),
	ssid = getE("ssid"),
	password = getE("password"),
	// autoScan = true,
	tableHeaderHTML = '<tr><th width="17%">Signal</th><th width="22%">SSID</th><th width="15%">Security</th><th width="8%">Ch.</th></tr>',
	selectedApElement = -1,
	selectedSsid = "",
	previousCall = new Date().getTime(),
	url = window.location.href,
	wifiIndicator, securityState,
	scanning = false, res;

function toggleScan(onoff) {
	if (onoff) {
		showLoading("hide");
		scanning = false;
	} else {
		showLoading();
		scanning = true;
	}
}

function compare(a, b) {
	if (a.r > b.r) return -1;
	if (a.r < b.r) return 1;
	return 0;
}


//         WIFI_AUTH_OPEN = 0,        	  /**< authenticate mode : open */
//         WIFI_AUTH_WEP = 1,             /**< authenticate mode : WEP */
//         WIFI_AUTH_WPA_PSK = 2,         /**< authenticate mode : WPA_PSK */
//         WIFI_AUTH_WPA2_PSK = 3,        /**< authenticate mode : WPA2_PSK */
//         WIFI_AUTH_WPA_WPA2_PSK = 4,    /**< authenticate mode : WPA_WPA2_PSK */
//         WIFI_AUTH_WPA2_ENTERPRISE = 5, /**< authenticate mode : WPA2_ENTERPRISE */
//         WIFI_AUTH_WPA3_PSK = 6,        /**< authenticate mode : WPA3_PSK */
//         WIFI_AUTH_WPA2_WPA3_PSK = 7,   /**< authenticate mode : WPA2_WPA3_PSK */
//         WIFI_AUTH_WAPI_PSK,

function getStatus(enc, hid) {
	var buff = "";
	if (enc == 0) buff = "Open";
	else if (enc == 1) buff = "Wep&nbsp;&#128274;";
	else if (enc == 2) buff = "Wpa&nbsp;&#128274;";
	else if (enc == 3) buff = "Wpa2 &nbsp;&#128274;";
	else if (enc == 4) buff = "Wpa&nbsp;/&nbsp;Wpa2&nbsp;&#128274;";
	else if (enc == 5) buff = "WPA2&nbsp;EP;&#128274;";
	else if (enc == 6) buff = "Wpa3_PSK&nbsp;&#128274;";
	else if (enc == 7) buff = "Wpa2&nbsp;/&nbsp;Wpa3&nbsp;&#128274;";
	if (hid == 1) buff += "&#128123;";
	return buff
}
function scan() {
	if (scanning) return;
	toggleScan(false);
	getResponse('data/APScanResults.json', function (responseText, status) {
		try {
			if (responseText == "false") return setTimeout(function () { scanning = false;scan(); }, 1000);
			res = JSON.parse(responseText);
			log("RESPONSE  ~ ", res, true)
			notify();
			toggleScan(true);
		} catch (err) {
			log("INVALID   ~ ", responseText, false)
			console.error(err)
			notify('Failed to parse scan results! (E0)');
			scanning = false;
			return
		}
		res.aps = res.aps.sort(compare);
		networkInfo.innerHTML = res.aps.length;
		// if (res.aps.length == 0) scan()
		apMAC.innerHTML = "";
		if (res.multiAPs == 1) tableHeaderHTML = '<tr onclick><th width="17%">Signal</th><th width="22%">SSID</th><th width="15%">Security</th><th width="8%">Ch.</th></tr>';
		var tr = '';
		if (res.aps.length > 0) tr += tableHeaderHTML;

		for (var i = 0; i < res.aps.length; i++) {

			// if (res.aps[i].se == 1) tr += '<tr class="selected" onclick="select(' + res.aps[i].i + ')">';
			tr += '<tr id = "tr' + i + '" class = "darken-on-hover" onclick="select(' + i + ')">';

			if (getStatus(res.aps[i].e) === "Open") { securityState = '' } else { securityState = 'L' }
			if (-89 > res.aps[i].r) {
				wifiIndicator = 's0' + securityState
			} else if (-88 > res.aps[i].r) {
				wifiIndicator = 's1' + securityState
			} else if (-77 > res.aps[i].r) {
				wifiIndicator = 's2' + securityState
			} else if (-66 > res.aps[i].r) {
				wifiIndicator = 's3' + securityState
			} else {
				wifiIndicator = 's4' + securityState
			}

			var signalPercent = Math.round((1 - ((res.aps[i].r + 30) / -70)) * 100);
			if (signalPercent > 100) signalPercent = 100;
			if (i == 0) { var tdID = ' id="resizeEventTD"' } else { var tdID = '' }
			tr += '<td class="WiFi"' + tdID + '><div>' + eval(wifiIndicator) + '</div><div><span style="background:linear-gradient(135deg, ' + getColor(signalPercent) + ' ' + signalPercent + '%,rgba(0,0,0,0.15) ' + signalPercent + '%)"></span><span style="color:' + getColor(signalPercent, true) + '">' + signalPercent + '</span></div></td>';
			tr += '<td>' + escapeHTML(res.aps[i].ss) + '</td>';
			tr += '<td>' + getStatus(res.aps[i].e, res.aps[i].h) + '</td>';
			tr += '<td>' + res.aps[i].c + '</td>';
			tr += '</tr>';
		}
		table.innerHTML = tr;
		var chCounts = {};
		for (var c = 1; c <= 13; c++) chCounts[c] = 0;
		for (var k = 0; k < res.aps.length; k++) {
			var ch = res.aps[k].c;
			if (ch >= 1 && ch <= 13) chCounts[ch] = (chCounts[ch] || 0) + 1;
		}
		var bestCh = 1;
		[1, 6, 11].forEach(function (ch) { if (chCounts[ch] < chCounts[bestCh]) bestCh = ch; });
		apMAC.innerText = "Ch1:" + chCounts[1] + "  Ch6:" + chCounts[6] + "  Ch11:" + chCounts[11] + "  |  Best Ch: " + bestCh;
		checkSize()
		fadeIn();
	}, function () {
		toggleScan(true);
		fadeIn();
		notify("ERROR: Failed to scan for networks! (E1)")
	});
}

function getColor(value, lighten) {
	var lightness = 50;
	var saturation = 75;
	if (lighten == true) lightness = 90
	if (value > 120) value = 100
	if (value > 90) saturation = 60;
	value = 100 - value;
	var hue = ((1 - (value / 87)) * 100).toString(10);
	return ["hsl(", hue, "," + saturation + "%," + lightness + "%)"].join("");
}


function select(num) {
	el = getE("tr" + num);
	selectedSsid = res.aps[num].ss;
	getE("ssid").innerText = selectedSsid;
	if (selectedApElement != -1) {
		selectedApElement.classList.remove("selected")
	}
	selectedApElement = el;
	el.classList.add("selected");
	getE("password").focus();

}


function connect() {
	if (selectedApElement == -1) return alert("INFO: No Wi-Fi network selected!");
	showLoading();
	var payload = { ssid: selectedSsid, password: password.value };
	getResponse('data/settingsSave.json', function (responseText) {
		if (responseText == "true") {
			indicate(true);
			restart(true);
			notify("Reconnect to Wi-Fi network (E2)", 2000);
		} else {
			indicate(false);
			notify("Failed to save settings! (E3)");
		}
	}, function () {
		indicate(false);
		notify("ERROR: Failed to save settings! (E4)");
	}, null, "POST", JSON.stringify(payload));
}


/* Add event listener for WiFi signal icons */
window.onresize = function (event) { checkSize() }
function checkSize() {
	try {
		var w = document.getElementById('resizeEventTD');
		if (w.clientWidth <= 99) {
			document.getElementById('apscan').className = 'pointUp'
		} else {
			document.getElementById('apscan').className = ''
		}
	} catch (e) { }
}
scan();