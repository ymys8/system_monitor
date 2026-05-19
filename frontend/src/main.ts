import { MetricsConnection } from './connection';
import { Renderer }          from './renderer';

const WS_URL = `ws://${window.location.host}/ws`;

document.addEventListener('DOMContentLoaded', () => {
  const renderer = new Renderer();

  const connection = new MetricsConnection(
    WS_URL,

    (snapshot) => {
      renderer.update(
        snapshot,
        connection.getMaxRx(),
        connection.getMaxTx(),
      );
    },

    (connected) => {
      renderer.setConnected(connected);
    },
  );

  connection.connect();
});