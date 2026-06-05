const mqtt = require('mqtt');
const express = require('express');
const app = express();
const http = require('http').createServer(app);
const io = require('socket.io')(http);

app.use(express.static(__dirname));

const mqttClient = mqtt.connect('mqtt://igbt.eesc.usp.br:1883', { 
    clientId: 'ponte_backend_' + Math.random().toString(16).substr(2, 8),
    username: 'iotsel',
    password: 'w800btplus'
});

mqttClient.on('connect', () => {
    console.log("Conectado ao broker");
    mqttClient.subscribe('aerogerador/+/telemetria');
});

mqttClient.on('message', (topic, message) => {
    try {
        const idRecebido = topic.split('/')[1]; 
        const payload = JSON.parse(message.toString());
        
        io.emit('telemetria', { id: idRecebido, dados: payload });
    } catch (erro) {
        console.error("❌ Erro ao ler JSON do MQTT:", erro.message);
    }
});

io.on('connection', (socket) => {
    console.log('🌐 [WEB] Novo navegador conectado ao painel!');

    socket.on('enviar_comando', (comandoRecebido) => {
        const topico = `aerogerador/${comandoRecebido.id}/comandos`;
        mqttClient.publish(topico, comandoRecebido.payload);
        console.log(`🚀 [PONTE] Comando enviado para ${topico}: ${comandoRecebido.payload}`);
    });
});


http.listen(3000, () => {
    console.log("\n=========================================");
    console.log("🚀 Servidor Ponte iniciado com sucesso!");
    console.log("👉 Acesse no seu navegador: http://localhost:3000");
    console.log("=========================================\n");
});