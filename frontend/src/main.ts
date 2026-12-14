import { mount, unmount } from 'svelte'
import './app.css'
import App from './App.svelte'
import { connect, disconnect } from './lib/connection.svelte'

connect()

const app = mount(App, {
  target: document.getElementById('app')!,
})

if (import.meta.hot) {
  import.meta.hot.dispose(() => {
    disconnect()
    unmount(app)
  })
}

export default app
