import Link from "next/link";

export default function NotFound() {
    return (
        <main className="section">
            <div className="container">
                <h1>Page not found</h1>
                <Link href="/" className="btn-primary">Return home</Link>
            </div>
        </main>
    );
}
