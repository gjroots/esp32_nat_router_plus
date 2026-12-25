var versionCell = getE("version"),
	ipGateway = getE("ipGatewayAddress"),
	ssid,
	ipAddress,
	dns,
	connection = getE("connection"),
	connectedUserCount = getE('clientsFound'),
	connectedUsers = getE('users'),
	filterList = getE("filterList"),
	filterListCount = getE("filterListCount"),
	ap_rss = 0,
	wifiAuthFail,
	tableHeaderHTML,
	otaProgress = false,
	filterListType,
	clients = [],
	filterListData = [];

function getData() {
	if (otaProgress) return;
	getResponse('data/sysinfo.json',
		function (responseText) {
			notify();
			try {
				var res = JSON.parse(responseText);
				log("RESPONSE  ~ ", res, true)
			} catch (err) {
				log("INVALID   ~ ", responseText, false)
				console.error(err)
				return
			}
			// console.log(res.clients.length)
			ssid = res.ssid;
			ipAddress = res.ipAddress;
			dns = res.dns;
			ap_rss = res.rss;
			wifiAuthFail = res.wifiAuthFail;
			clients = res.clients;
			versionCell.innerHTML = version;
			filterListData = res.filterList;
			filterListType = res.filterListType;
			fadeIn();
			users();
			ap_connection();
			filter_list();
			getPortmap();

		}, function () {
			notify('ERROR: Failed to load sysinfo.json (E0)');
			fadeIn();
		});
}

function bytesToSize(bytes) {
	var sizes = [' bytes', 'KB', 'MB', 'GB', 'TB'];
	if (bytes == 0) return '0 Byte';
	var i = parseInt(Math.floor(Math.log(bytes) / Math.log(1024)));
	return Math.round(bytes / Math.pow(1024, i), 2) + '' + sizes[i];
};

getData();
infoInterval = setInterval(getData, 3000);



function upload_file() {
	var data = getE("file_select").files[0];

	request = new XMLHttpRequest();

	request.open("POST", "/ota", true);

	request.setRequestHeader('X-Requested-With', 'XMLHttpRequest');

	request.upload.addEventListener("progress", function (event) {
		otaProgress = true;

		if (event.lengthComputable) {
			var progress = Math.floor((event.loaded / event.total) * 100);
			notify("file uploading Status: " + progress + " %");
			showLoading();
		}

	});

	request.onreadystatechange = function () {

		if (request.readyState === XMLHttpRequest.DONE) {

			var status = request.status;

			if (status >= 200 && status < 400) {

				notify("OTA Update Success - Restarting", 2000);
				fadeIn();
				indicate(true);
				otaProgress = false;
				autoReload();

			} else if (status === 401 || status === 403) {
				window.location.href = "/login";
			} else {

				notify(request.responseText || "ERROR: OTA update ERROR (E1)", 3000)
				fadeIn();
				indicate(false);
				data = "";
				otaProgress = false;
				autoReload();

			}

		}

	};

	request.send(data);
	return false;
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

function ap_connection() {
	var state = (ap_rss != 0);
	var svgImg = state ? soC : soD;
	var signalPercent = ap_rss;
	if (ap_rss != 0) {
		signalPercent = Math.round((1 - ((ap_rss + 30) / -70)) * 100);
		if (signalPercent > 100) signalPercent = 100;
	}

	var tr = '<tr><td>Wifi status</td>';
	tr += '<td><div>' + svgImg + '</div><div><span style="background:linear-gradient(135deg, ' + getColor(signalPercent) + ' ' + signalPercent + '%,rgba(0,0,0,0.15) ' + signalPercent + '%)"></span><span style="color:' + getColor(signalPercent, true) + '">' + signalPercent + '</span></div></td>';
	tr += '<td class=' + (state ? "green" : "red") + '><b>' + (state ? ssid : (wifiAuthFail ? "wifi Auth Fail" : 'Disconnected')) + '<b></td><tr>';
	connection.innerHTML = tr;

	tr = '<tr><td>IP / DNS</td><td><b>' + ipAddress + '</b></td><td>' + dns + '</td></tr>';
	ipGateway.innerHTML = (ap_rss != 0) ? tr : "";
}
function users() {
	console.log("clients: ", clients.length)
	connectedUserCount.innerHTML =  clients.length;
	var tr = '';
	if (clients.length > 0) {
		tableHeaderHTML = '<tr><th>IP Address</th><th>MAC Address</th><th>Action</th></tr>';
		tr += tableHeaderHTML;

		for (var i = 0; i < clients.length; i++) {
			tr += '<tr><td>' + clients[i].ipAddress + ' </td><td>' + clients[i].macAddress +
				'</td><td><button onclick="add_mac_to_filter_list(' + i + ');">Add</button> ' +
				'<button class="redBtn" onclick="kickClient(' + i + ');">Kick</button></td></tr>';
			connectedUsers.innerHTML = tr;
		}
	}
}


function filter_list() {
	console.log("clients: ", filterListData.length)
	filterListCount.innerHTML =  filterListData.length;
	var tr = '';
	tableHeaderHTML = '<tr><th>ID</th><th>MAC Address</th><th>Remove</th></tr>';
		tr += tableHeaderHTML;
		filterList.innerHTML = tr;
	if (filterListData.length > 0) {

		for (var i = 0; i < filterListData.length; i++) {
			var id = i + 1;
			tr += '<tr><td>' + id + '</td><td>' + filterListData[i] + ' </td><td><button onclick="remove_mac_to_filter_list('+i+');">Remove</button></td></tr>';
			filterList.innerHTML = tr;
		}
	}
	var IsAllowList = (filterListType === "Allow");
	tr += '<tr><td></td>'
	tr += '<td><label for="Allow" class="radioContainer">Alow&nbsp <input type="radio" name="filter_type" onchange="filter_list_type()" id="Allow"'+ (IsAllowList? "checked":"") + '><label class="radio" for="Allow"></label></label></td>';
	tr += '<td><label for="Deny" class="radioContainer">Deny&nbsp <input type="radio" name="filter_type" onchange="filter_list_type()"  id="Deny"'+ (IsAllowList? "":"checked") +'><label class="radio" for="Deny"></label></label></td>';
	tr += '</tr>'
	filterList.innerHTML = tr;
}


function saveSettings(data) {
	showLoading();
	getResponse('data/settingsSave.json', function (responseText) {
		if (responseText == "true") {
			indicate(true);
			notify("Settings have been saved. (M3)", 2000);
		} else {
			indicate(false);
			notify("Failed to save settings! (E2)");
		}
	}, function () {
		indicate(false);
		notify("ERROR: Failed to save settings! (E3)");
	}, null, "POST", JSON.stringify(data));
}


function kickClient(num) {
	showLoading();
	var url = 'data/kickClient.json?mac=' + encodeURIComponent(clients[num].macAddress);
	getResponse(url, function (resp) {
		if (resp == "true") {
			indicate(true);
			notify("Client disconnected", 2000);
			getData();
		} else {
			indicate(false);
			notify("Failed to disconnect client");
		}
	}, function () { indicate(false); }, null, "POST");
}

function add_mac_to_filter_list(num){
	saveSettings({ add_mac_address: clients[num].macAddress });
}

function remove_mac_to_filter_list(num){
	saveSettings({ remove_mac_address: filterListData[num] });
}

function filter_list_type(){
	saveSettings({ filter_list_type: getE("Allow").checked ? "Allow" : "Deny" });
}

function getPortmap() {
	getResponse('data/portmap.json', function (responseText) {
		try {
			var res = JSON.parse(responseText);
			var rules = res.rules || [];
			getE('portmapCount').innerText = rules.length;
			var tr = '<tr><th>Proto</th><th>Ext</th><th>Internal IP</th><th>Int</th><th>Action</th></tr>';
			for (var i = 0; i < rules.length; i++) {
				var r = rules[i];
				tr += '<tr><td>' + r.proto + '</td><td>' + r.extPort + '</td><td>' + r.intIp + '</td><td>' + r.intPort +
					'</td><td><button onclick="delPortmap(\'' + r.proto + '\',' + r.extPort + ')">Remove</button></td></tr>';
			}
			getE('portmapList').innerHTML = tr;
		} catch (e) {}
	});
}

function addPortmap() {
	var proto = getE('pmProto').value;
	var extPort = getE('pmExtPort').value;
	var intIp = getE('pmIntIp').value;
	var intPort = getE('pmIntPort').value;
	if (!extPort || !intIp || !intPort) return notify("Fill all portmap fields");
	showLoading();
	var url = 'data/portmapSave.json?action=add&proto=' + encodeURIComponent(proto) +
		'&extPort=' + encodeURIComponent(extPort) +
		'&intIp=' + encodeURIComponent(intIp) +
		'&intPort=' + encodeURIComponent(intPort);
	getResponse(url, function (resp) {
		if (resp == "true") {
			indicate(true);
			getE('pmExtPort').value = '';
			getE('pmIntPort').value = '';
			getPortmap();
		} else {
			indicate(false);
			notify("Failed to add portmap");
		}
	}, function () { indicate(false); }, null, "POST");
}

function delPortmap(proto, extPort) {
	showLoading();
	var url = 'data/portmapSave.json?action=del&proto=' + encodeURIComponent(proto) +
		'&extPort=' + encodeURIComponent(extPort);
	getResponse(url, function (resp) {
		if (resp == "true") {
			indicate(true);
			getPortmap();
		} else {
			indicate(false);
			notify("Failed to remove portmap");
		}
	}, function () { indicate(false); }, null, "POST");
}
