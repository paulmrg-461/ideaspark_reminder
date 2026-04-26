import * as functions from "firebase-functions";
import * as admin from "firebase-admin";

admin.initializeApp();

interface TaskDoc {
  name: string;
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
  ai_tip: string;
}

async function getGeminiTip(taskNames: string[]): Promise<string> {
  const apiKey = functions.config().gemini?.key ?? "";
  if (!apiKey || taskNames.length === 0) return "";

  const prompt = `Eres asistente de productividad. Tareas pendientes: ${taskNames.slice(0, 5).join(", ")}. Da UN consejo breve en español, máximo 55 caracteres, sin punto final.`;

  const res = await fetch(
    `https://generativelanguage.googleapis.com/v1beta/models/gemini-1.5-flash:generateContent?key=${apiKey}`,
    {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({
        contents: [{parts: [{text: prompt}]}],
        generationConfig: {maxOutputTokens: 25, temperature: 0.7},
      }),
    }
  );

  if (!res.ok) return "";
  const data = (await res.json()) as { candidates?: Array<{ content?: { parts?: Array<{ text?: string }> } }> };
  const tip = data.candidates?.[0]?.content?.parts?.[0]?.text?.trim() ?? "";
  return tip.slice(0, 55);
}

export const espTasks = functions.https.onRequest(async (req, res) => {
  const token = req.headers["x-esp-token"];
  const validToken = functions.config().esp?.token ?? "";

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
    .where("status", "in", ["pending", "inProgress"])
    .orderBy("dueDate", "asc")
    .get();

  const tasks = snapshot.docs.map((doc) => {
    const d = doc.data() as TaskDoc;
    return {
      name: d.name ?? "",
      dueDate: d.dueDate.toDate(),
      priority: d.priority ?? "medium",
    };
  });

  const urgent: UrgentTask[] = tasks
    .filter((t) => t.dueDate <= in24h)
    .map((t) => ({
      name: t.name.slice(0, 16),
      dueDate: t.dueDate.toISOString(),
    }));

  const aiTip = await getGeminiTip(tasks.map((t) => t.name));

  const body: EspResponse = {
    urgent,
    pending_count: tasks.length,
    next_task: tasks[0]?.name.slice(0, 18) ?? "",
    ai_tip: aiTip,
  };

  res.json(body);
});
