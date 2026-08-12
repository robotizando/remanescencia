/*
 * Aciona o objeto e mantem o botao refletindo o estado real do hardware.
 *
 * Sem JavaScript a pagina continua funcionando: o <form> faz POST direto
 * em /api/trigger e o firmware devolve 303 de volta para ca'. Isso importa
 * porque a janelinha de captive portal do iOS e' um navegador limitado.
 */
(function () {
    'use strict';

    var corpo = document.body;
    var id = parseInt(corpo.getAttribute('data-object-id'), 10);
    var tipo = corpo.getAttribute('data-kind');

    var form = document.getElementById('acionar-form');
    var botao = document.getElementById('acionar');
    var estado = document.getElementById('estado');

    if (!form || !botao || !id) {
        return;
    }

    var ROTULOS = {
        toggle: { on: 'Ligado', off: 'Desligado' },
        pulse:  { on: 'Gaveta em movimento', off: 'Parado' },
        audio:  { on: 'Tocando', off: 'Em silencio' }
    };

    function desenhar(dados) {
        var obj = null;
        for (var i = 0; i < dados.objects.length; i++) {
            if (dados.objects[i].id === id) {
                obj = dados.objects[i];
                break;
            }
        }
        if (!obj) {
            return;
        }

        var ligado = obj.on || obj.busy;
        var rotulo = ROTULOS[tipo] || ROTULOS.toggle;

        botao.classList.toggle('ligado', ligado);
        estado.textContent = ligado ? rotulo.on : rotulo.off;
    }

    function pedir(url, opcoes) {
        return fetch(url, opcoes).then(function (r) { return r.json(); });
    }

    function acionar() {
        botao.disabled = true;
        pedir('/api/trigger?id=' + id, { method: 'POST' })
            .then(desenhar)
            .catch(function () { /* sem rede: o polling corrige depois */ })
            .then(function () {
                /* Espelha o rate-limit do firmware, para o botao nao
                 * aceitar toque que seria descartado do outro lado. */
                setTimeout(function () { botao.disabled = false; }, 600);
            });
    }

    form.addEventListener('submit', function (e) {
        e.preventDefault();
        acionar();
    });

    function consultar() {
        pedir('/api/status').then(desenhar).catch(function () {});
    }

    consultar();
    setInterval(consultar, 1000);
}());
