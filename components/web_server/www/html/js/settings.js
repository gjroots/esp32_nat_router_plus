var ssid = getE('ssid'),
	password = getE('password'),
	ent_username = getE('enterprise_username'),
	ent_identity = getE('enterprise_identity'),
	apSsid = getE('apSsid'),
	apPassword = getE('apPassword'),
	apHidden = getE('apHidden'),
	macAp = getE('macAp'),
	randMacAp = getE('randMacAp'),
	staticIP = getE('staticIP'),
	subnetMask = getE('subnetMask'),
	gateway = getE('gateway'),
	dnsIP = getE('dnsIp'),
	CustomDns = getE('CustomDns'),
	darkMode = getE('darkMode'),
	ledEnable = getE('useLed'),
	webServer = getE('webServer'),
	macFilter = getE('macFilter'),
	apIP = getE('apIP'),
	macContainer = getE('macContainer'),
	dnsIpContainer = getE('dnsIpContainer'),
	nextDnsUrlContainer = getE('nextDnsUrlContainer'),
	adminUsername = getE('adminUsername'),
	adminPassword = getE('adminPassword'),
	maxLoginAttempts = getE('maxLoginAttempts'),
	blockingTimeMin = getE('blockingTimeMin'),
	hostnameInput = getE('hostname'),
	watchdogSecInput = getE('watchdogSec'),
	rebootHoursInput = getE('rebootHours'),
	txPowerSelect = getE('txPower'),
	apBandwidthSelect = getE('apBandwidth'),
	res = '',
	checkboxChanges,
	inputChanges;

/* Add listeners to checkboxes */

randMacAp.addEventListener("change", switchMAC, false);
CustomDns.addEventListener("change", dns_Ip, false);

function getData() {
	getResponse('data/settings.json', function (responseText) {
		// try {
		// 	res = JSON.parse(responseText);
		// } catch (e) {
		// 	fadeIn();
		// 	notify("ERROR: Failed to load settings.json (E2)");
		// 	return;
		// }
		try {
			res = JSON.parse(responseText);
			log("RESPONSE  ~ ", res, true)
		} catch (err) {
			log("INVALID   ~ ", responseText, false)
			console.error(err)
			fadeIn();
			notify("ERROR: Failed to load settings.json (E2)");
			return
		}
		ssid.value = res.ssid;
		password.value = res.password;
		ent_username.value = res.entUsername;
		ent_identity.value = res.entIdentity;
		apSsid.value = res.apSsid;
		apPassword.value = res.apPassword;
		apHidden.checked = !!res.apHidden;
		staticIP.value = res.staticIP;
		subnetMask.value = res.subnetMask;
		gateway.value = res.gateWay;
		macAp.value = res.macAp;
		apIP.value = res.apIP;
		dnsIP.value = res.dnsIP;
		randMacAp.checked = res.randMacAp;
		CustomDns.checked = res.CustomDns;
		ledEnable.checked = res.ledEnable;
		darkMode.checked = res.darkMode;
		webServer.checked = res.webServer;
		macFilter.checked = res.macFilterEnabled;
		adminUsername.value = res.authUsername;
		adminPassword.value = res.authPassword
		maxLoginAttempts.value = res.maxLoginAttempts
		blockingTimeMin.value = res.blockingTimeMin
		hostnameInput.value = res.hostname || '';
		watchdogSecInput.value = (typeof res.watchdogSec !== 'undefined') ? res.watchdogSec : 0;
		rebootHoursInput.value = (typeof res.rebootHours !== 'undefined') ? res.rebootHours : 0;
		txPowerSelect.value = String(res.txPower || 80);
		apBandwidthSelect.value = String(res.apBandwidth || 20);
		switchMAC();
		dns_Ip();
		// nextDNS();
		fadeIn();
	}, function () {
		notify("ERROR: Reset the settings  (E4)");
		fadeIn();
	});
}

function saveSettings() {
	showLoading();
	var payload = {
		ssid: ssid.value,
		password: password.value,
		ent_username: ent_username.value,
		ent_identity: ent_identity.value,
		apSsid: apSsid.value,
		apPassword: apPassword.value,
		apHidden: apHidden.checked,
		staticIP: staticIP.value,
		subnetMask: subnetMask.value,
		gateway: gateway.value,
		apIP: apIP.value,
		macAp: macAp.value,
		dnsIP: dnsIP.value,
		adminUsername: adminUsername.value,
		adminPassword: adminPassword.value,
		maxLoginAttempts: parseInt(maxLoginAttempts.value, 10) || 5,
		blockingTimeMin: parseInt(blockingTimeMin.value, 10) || 1,
		hostname: hostnameInput.value,
		watchdogSec: parseInt(watchdogSecInput.value, 10) || 0,
		rebootHours: parseInt(rebootHoursInput.value, 10) || 0,
		txPower: parseInt(txPowerSelect.value, 10) || 80,
		apBandwidth: parseInt(apBandwidthSelect.value, 10) || 20,
		ledEnable: ledEnable.checked,
		randMacAp: randMacAp.checked,
		CustomDns: CustomDns.checked,
		darkMode: darkMode.checked,
		webServer: webServer.checked,
		macFilterEnable: macFilter.checked
	};

	getResponse('data/settingsSave.json', function (responseText) {
		if (responseText == "true") {
			getData();
			indicate(true);
			var uniqueKey = new Date();
			document.getElementById('darkStyle').setAttribute('href', 'dark.css?' + uniqueKey.getTime());
			defaultMetaColor();
			inputChanges = false;
			checkboxChanges = false;
		} else {
			indicate(false);
			notify("Failed to save settings! (E0)", 2000);
		}
	}, function () {
		getResponse('data/settings.json', function (responseText) {
			getData();
			indicate(true);
			var uniqueKey = new Date();
			document.getElementById('darkStyle').setAttribute('href', 'dark.css?' + uniqueKey.getTime());
			defaultMetaColor();
			inputChanges = false;
			checkboxChanges = false;
		}, function () {
			indicate(false);
			notify("ERROR: Failed to save settings! (E3)");
		});
	}, null, "POST", JSON.stringify(payload));
}

function resetSettings() {
	if (confirm("Are you sure reset to default settings?") == true) {
		showLoading();
		getResponse('data/settingsReset.json', function (responseText) {
			if (responseText == "true") {
				getData();
				indicate(true);
				restart(true);
			} else {
				notify("Failed to reset settings! (E1)", 2500);
				indicate(false);
			}
		}, function () {
			notify("ERROR: Reset the settings (E4)");
			indicate(false);
		});
	}
	inputChanges = false;
	checkboxChanges = false;
}


function switchMAC() {
	if (randMacAp.checked)
		macContainer.classList.add("disabled");
	else
		macContainer.classList.remove("disabled");
}
function dns_Ip() {
	if (CustomDns.checked) {
		dnsIpContainer.classList.remove("disabled");
	} else {
		dnsIpContainer.classList.add("disabled");
	}
}

getData();

/* Detect form changes and display popup if not saved */
var form = document.getElementById("settings");
form.addEventListener("input", function () {
	inputChanges = true;
});
form.addEventListener("change", function () {
	checkboxChanges = true;
}, false);

window.addEventListener("beforeunload", function (e) {
	if (inputChanges || checkboxChanges) {
		var confirmationMessage = 'All changes will be lost!';
		(e || window.event).returnValue = confirmationMessage;
		return confirmationMessage;
	}
});
