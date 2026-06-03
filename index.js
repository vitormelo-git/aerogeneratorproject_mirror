const mqtt = require('mqtt');

// 1. Configurando a conexão com o broker da faculdade
const client = mqtt.connect('mqtt://igbt.eesc.usp.br:1883', { 
    clientId: 'publicador_' + Math.random().toString(16).substr(2, 8),
    username: 'iotsel',
    password: 'w800btplus'
});

client.on('connect', () => {
    console.log(" Conectado ao broker MQTT para envio!");

    // 2. Os dados simulados da telemetria (o seu JSON)
    const dadosTelemetria = {
        torre: 120.5,
        biruta: 15.2,
        relativo: -10.5,
        pa: 45.0,
        potencia: 350.5,
        invertido: 0
    };

    // 3. Converte o objeto JavaScript para uma String JSON
    const payloadTexto = JSON.stringify(dadosTelemetria);

    // 4. Publica a string no tópico de teste
    client.publish('teste/topico', payloadTexto, () => {
        console.log(` Mensagem enviada com sucesso para o tópico 'teste/topico'!`);
        console.log(` Conteúdo: ${payloadTexto}`);
        
        // Encerra a conexão para o script finalizar sozinho (igual ao mosquitto_pub)
        client.end(); 
    });
});

// Tratamento de erros caso a internet ou o broker caiam
client.on('error', (erro) => {
    console.error(" Erro na conexão:", erro.message);
});