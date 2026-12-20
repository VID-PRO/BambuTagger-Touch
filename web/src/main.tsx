import React from 'react';
import ReactDOM from 'react-dom/client';
import './styles.css';
import App from './App';
import { TouchProvider } from './lib/store';

ReactDOM.createRoot(document.getElementById('root')!).render(
  <React.StrictMode>
    <TouchProvider>
      <App />
    </TouchProvider>
  </React.StrictMode>,
);
