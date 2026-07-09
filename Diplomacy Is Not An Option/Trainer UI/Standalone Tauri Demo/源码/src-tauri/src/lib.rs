use std::{
    env,
    fs::OpenOptions,
    io::{Read, Write},
    net::{TcpStream, ToSocketAddrs},
    path::{Path, PathBuf},
    process::{Child, Command, Stdio},
    sync::Mutex,
    thread,
    time::Duration,
};
use tauri::Manager;

#[derive(Default)]
struct BridgeProcess {
    child: Mutex<Option<Child>>,
}

impl Drop for BridgeProcess {
    fn drop(&mut self) {
        if let Ok(mut child) = self.child.lock() {
            if let Some(mut process) = child.take() {
                let _ = process.kill();
            }
        }
    }
}

#[tauri::command]
fn ensure_bridge(state: tauri::State<'_, BridgeProcess>) -> Result<String, String> {
    ensure_bridge_started(&state)
}

fn ensure_bridge_started(state: &BridgeProcess) -> Result<String, String> {
    log_backend_event("ensure bridge requested");
    if bridge_is_healthy() {
        log_backend_event("bridge is already healthy");
        return Ok("already-running".to_string());
    }

    let python = locate_python()?;
    let backend_root = locate_backend_root()?;
    log_backend_event(&format!(
        "starting bridge: python={}, backend_root={}",
        python.display(),
        backend_root.display()
    ));
    let mut command = Command::new(&python);
    command
        .arg(".\\run_bridge.py")
        .arg("--port")
        .arg("8765")
        .current_dir(&backend_root)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null());

    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        command.creation_flags(0x08000000);
    }

    let child = command.spawn().map_err(|error| {
        format!(
            "failed to start bridge with {} in {}: {error}",
            python.display(),
            backend_root.display()
        )
    })?;
    log_backend_event(&format!("bridge child spawned: pid={}", child.id()));

    *state
        .child
        .lock()
        .map_err(|_| "bridge process state lock failed".to_string())? = Some(child);

    for _ in 0..50 {
        if bridge_is_healthy() {
            log_backend_event("bridge became healthy");
            return Ok("started".to_string());
        }
        thread::sleep(Duration::from_millis(100));
    }

    Err("bridge process started, but 127.0.0.1:8765 did not become healthy".to_string())
}

fn bridge_is_healthy() -> bool {
    let address = match ("127.0.0.1", 8765).to_socket_addrs() {
        Ok(mut addresses) => match addresses.next() {
            Some(address) => address,
            None => return false,
        },
        Err(_) => return false,
    };
    let Ok(mut stream) = TcpStream::connect_timeout(&address, Duration::from_millis(250)) else {
        return false;
    };
    let _ = stream.set_read_timeout(Some(Duration::from_millis(500)));
    let _ = stream.set_write_timeout(Some(Duration::from_millis(500)));
    if stream
        .write_all(b"GET /health HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n")
        .is_err()
    {
        return false;
    }
    let mut response = String::new();
    stream.read_to_string(&mut response).is_ok()
        && response.contains("200 OK")
        && response.contains("python-bridge")
}

fn initialize_bridge_features() -> Result<(), String> {
    log_backend_event("auto initialization requested");
    let attach = post_bridge("/attach", "{}")?;
    log_backend_event(&format!("attach response: {}", compact_log_line(&attach)));
    for hook in ["init", "wood", "stone", "iron"] {
        let response = post_bridge("/hook", &format!(r#"{{"name":"{hook}","enabled":true}}"#))?;
        log_backend_event(&format!(
            "hook {hook} response: {}",
            compact_log_line(&response)
        ));
    }
    Ok(())
}

fn post_bridge(path: &str, body: &str) -> Result<String, String> {
    let mut stream = TcpStream::connect(("127.0.0.1", 8765))
        .map_err(|error| format!("bridge connect failed: {error}"))?;
    let _ = stream.set_read_timeout(Some(Duration::from_secs(10)));
    let _ = stream.set_write_timeout(Some(Duration::from_secs(10)));
    let request = format!(
        "POST {path} HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{body}",
        body.len()
    );
    stream
        .write_all(request.as_bytes())
        .map_err(|error| format!("bridge request failed: {error}"))?;
    let mut response = String::new();
    stream
        .read_to_string(&mut response)
        .map_err(|error| format!("bridge response failed: {error}"))?;
    if response.contains("200 OK") && response.contains(r#""ok": true"#) {
        Ok(response)
    } else {
        log_backend_event(&format!(
            "bridge post failed for {path}: {}",
            compact_log_line(&response)
        ));
        Err(response)
    }
}

fn compact_log_line(value: &str) -> String {
    value
        .replace("\r", "")
        .replace("\n", " ")
        .chars()
        .take(800)
        .collect()
}

fn log_backend_event(message: &str) {
    let Ok(exe) = env::current_exe() else {
        return;
    };
    let Some(dir) = exe.parent() else {
        return;
    };
    let path = dir.join("backend-startup.log");
    if let Ok(mut file) = OpenOptions::new().create(true).append(true).open(path) {
        let _ = writeln!(file, "{message}");
    }
}

fn locate_python() -> Result<PathBuf, String> {
    let candidates = [
        env::var_os("DINO_TRAINER_PYTHON").map(PathBuf::from),
        Some(PathBuf::from(r"D:\Environment\Python\Python313\python.exe")),
        Some(PathBuf::from("python")),
    ];
    candidates
        .into_iter()
        .flatten()
        .find(|candidate| candidate == Path::new("python") || candidate.is_file())
        .ok_or_else(|| "python runtime was not found".to_string())
}

fn locate_backend_root() -> Result<PathBuf, String> {
    if let Some(root) = env::var_os("DINO_TRAINER_BACKEND_ROOT").map(PathBuf::from) {
        if root.join("run_bridge.py").is_file() {
            return Ok(root);
        }
    }

    let mut starts = Vec::new();
    if let Ok(path) = env::current_exe() {
        if let Some(parent) = path.parent() {
            starts.push(parent.to_path_buf());
        }
    }
    if let Ok(path) = env::current_dir() {
        starts.push(path);
    }

    for start in starts {
        for ancestor in start.ancestors() {
            let direct = ancestor.to_path_buf();
            if direct.join("run_bridge.py").is_file() {
                return Ok(direct);
            }

            let sibling = ancestor.join("Standalone版").join("源码");
            if sibling.join("run_bridge.py").is_file() {
                return Ok(sibling);
            }
        }
    }

    Err("backend root was not found; set DINO_TRAINER_BACKEND_ROOT to Standalone版\\源码".to_string())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .manage(BridgeProcess::default())
        .invoke_handler(tauri::generate_handler![ensure_bridge])
        .setup(|app| {
            let state = app.state::<BridgeProcess>();
            if let Err(error) = ensure_bridge_started(&state) {
                log_backend_event(&format!("backend startup failed: {error}"));
                eprintln!("backend startup failed: {error}");
            }
            if let Err(error) = initialize_bridge_features() {
                log_backend_event(&format!("backend auto initialization failed: {error}"));
                eprintln!("backend auto initialization failed: {error}");
            }
            Ok(())
        })
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
