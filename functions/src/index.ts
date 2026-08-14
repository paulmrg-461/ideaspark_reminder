import * as functions from "firebase-functions";
import * as admin from "firebase-admin";

admin.initializeApp();

interface TaskDoc {
  name: string;
  description: string;
  dueDate: admin.firestore.Timestamp;
  priority: string;
  status: string;
}

interface UrgentTask {
  name: string;
  dueDate: string;
}

interface EspResponse {
  urgent: UrgentTask[];
  pending_count: number;
  next_task: string;
  description: string;
  ai_tip: string;
}

function sanitize(s: string): string {
  return s
    .normalize("NFD")
    .replace(/[\u0300-\u036f]/g, "")
    .replace(/[^\x20-\x7E]/g, "")
    .trim();
}

async function getAiTip(taskNames: string[]): Promise<string> {
  const apiKey = process.env.DEEPSEEK_API_KEY ?? functions.config().deepseek?.key ?? "";
  if (!apiKey || taskNames.length === 0) return "";

  const prompt = `Eres asistente de productividad. Tareas pendientes: ${taskNames.slice(0, 5).join(", ")}. Da UN consejo breve en español, máximo 55 caracteres, sin punto final. Responde solo con el consejo.`;

  const res = await fetch(
    `https://api.deepseek.com/v1/chat/completions`,
    {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        "Authorization": `Bearer ${apiKey}`,
      },
      body: JSON.stringify({
        model: "deepseek-chat",
        messages: [{role: "user", content: prompt}],
        temperature: 0.7,
        max_tokens: 25,
      }),
    }
  );

  if (!res.ok) return "";
  const data = (await res.json()) as { choices?: Array<{ message?: { content?: string } }> };
  const tip = data.choices?.[0]?.message?.content?.trim() ?? "";
  return sanitize(tip).slice(0, 55);
}

export const espTasks = functions.https.onRequest(async (req, res) => {
  const token = req.headers["x-esp-token"];
  const validToken = process.env.ESP_TOKEN ?? functions.config().esp?.token ?? "";

  if (!validToken || token !== validToken) {
    res.status(401).json({error: "Unauthorized"});
    return;
  }

  const uid = req.query.uid as string | undefined;
  if (!uid) {
    res.status(400).json({error: "Missing uid"});
    return;
  }

  const db = admin.firestore();
  const in24h = new Date(Date.now() + 24 * 60 * 60 * 1000);

  const snapshot = await db
    .collection("users")
    .doc(uid)
    .collection("tasks")
    .get();

  const tasks = snapshot.docs
    .map((doc) => {
      const d = doc.data() as TaskDoc;
      return {
        name: sanitize(d.name ?? ""),
        description: sanitize(d.description ?? ""),
        dueDate: d.dueDate.toDate(),
        priority: d.priority ?? "medium",
        status: d.status ?? "",
      };
    })
    .filter((t) => t.status === "pending" || t.status === "inProgress")
    .sort((a, b) => a.dueDate.getTime() - b.dueDate.getTime());

  const urgent: UrgentTask[] = tasks
    .filter((t) => t.dueDate <= in24h)
    .map((t) => ({
      name: t.name.slice(0, 16),
      dueDate: t.dueDate.toISOString(),
    }));

  const aiTip = await getAiTip(tasks.map((t) => t.name));

  const body: EspResponse = {
    urgent,
    pending_count: tasks.length,
    next_task: tasks[0]?.name.slice(0, 18) ?? "",
    description: (tasks[0]?.description ?? "").slice(0, 240),
    ai_tip: aiTip,
  };

  res.json(body);
});
